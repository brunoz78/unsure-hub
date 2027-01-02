#!/usr/bin/env python3
"""Firmware und Webseiten über WLAN auf den Unsure Hub übertragen (Python ab 3.8, sonst nichts nötig).

    python tools/wlan_update.py <Ordner mit sureflap_hub.bin und sureflap_hub_web.bin>

Das OTA-Passwort wird abgefragt und nirgends gespeichert. Protokoll: siehe src/ota.c.
"""
import argparse
import getpass
import hashlib
import http.client
import json
import re
import secrets
import socket
import struct
import sys
import time
import urllib.request
from pathlib import Path

UDP_PORT = 3232
FIRMWARE, PAGES = 0, 100        # commands of the protocol
APP_MAX = 0x1C0000              # partitions.csv
PAGES_SIZE = 0x20000
BLOCK = 1460
RESTART_S = 240                 # Wi-Fi may take a few minutes after a restart
SETTLE_S = 40                   # a new firmware is kept once it has run 20 s with Wi-Fi


class Failed(Exception):
    pass


def firmware_version(image):
    """The version in the application description of an ESP-IDF image."""
    if len(image) < 0x120 or image[0] != 0xE9 or struct.unpack_from('<I', image, 0x20)[0] != 0xABCD5432:
        raise Failed('Die Firmware-Datei ist kein Image für den ESP32.')
    version, project = (image[at:at + 32].split(b'\0')[0].decode('ascii', 'replace') for at in (0x30, 0x50))
    if project != 'sureflap_hub':
        raise Failed(f'Die Firmware-Datei gehört zu einem anderen Projekt ({project}).')
    if len(image) > APP_MAX:
        raise Failed('Die Firmware-Datei ist zu gross.')
    return version


def fetch(hub, path, timeout=4):
    with urllib.request.urlopen(f'http://{hub}{path}', timeout=timeout) as answer:
        return answer.read()


def state(hub):
    """Version and number of the current start of the hub, None while it does not answer."""
    try:
        try:
            now = json.loads(fetch(hub, '/api/version'))
            return now['firmware'], now['boot']
        except urllib.error.HTTPError:    # before 0.1.4: its status needs no sign-in
            return json.loads(fetch(hub, '/api/status'))['firmware'], json.loads(fetch(hub, '/api/log'))['boot']
    except (OSError, http.client.HTTPException, ValueError, KeyError):
        return None


def auth_response(password, nonce, cnonce):
    key = hashlib.pbkdf2_hmac('sha256', hashlib.sha256(password.encode()).hexdigest().encode(),
                              f'{nonce}:{cnonce}'.encode(), 10000).hex()
    return hashlib.sha256(f'{key}:{nonce}:{cnonce}'.encode()).hexdigest()


def receive(udp, hub, seconds):
    """The next answer of the hub, None if there is none in time."""
    end = time.monotonic() + seconds
    while (left := end - time.monotonic()) > 0:
        udp.settimeout(left)
        try:
            data, sender = udp.recvfrom(256)
        except ConnectionResetError:    # Windows: nobody listens on that port
            continue
        except socket.timeout:
            return None
        if sender[0] == hub:
            return data.decode('ascii', 'replace')
    return None


def send(hub, password, command, image, what):
    """Transfers an image. The hub checks it, and restarts if it is in order."""
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.connect((hub, UDP_PORT))    # sends nothing: only tells the address of this computer
        me = probe.getsockname()[0]
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp, socket.socket() as server:
        udp.bind((me, 0))
        server.bind((me, 0))
        server.listen(1)
        invitation = f'{command} {server.getsockname()[1]} {len(image)} {hashlib.md5(image).hexdigest()}\n'
        for _ in range(5):
            udp.sendto(invitation.encode(), (hub, UDP_PORT))
            answer = receive(udp, hub, 3)
            if answer:
                break
        else:
            raise Failed('Der Hub antwortet nicht auf die Anfrage für ein Update (UDP-Port 3232).')
        while (later := receive(udp, hub, 0.3)):    # an answer to a repeated invitation: the last one counts
            answer = later
        if answer.startswith('OTA disabled'):
            raise Failed('Auf dem Hub ist kein OTA-Passwort gesetzt. Zuerst in den Einstellungen eines setzen.')
        found = re.fullmatch(r'AUTH ([0-9a-f]{64})', answer.strip())
        if not found:
            raise Failed(f'Unerwartete Antwort des Hubs: {answer!r}')
        cnonce = secrets.token_hex(32)
        udp.sendto(f'200 {cnonce} {auth_response(password, found[1], cnonce)}\n'.encode(), (hub, UDP_PORT))
        answer = receive(udp, hub, 20)
        if answer is None:
            raise Failed('Der Hub hat die Anmeldung nicht beantwortet. Bitte noch einmal versuchen.')
        if answer.strip() != 'OK':
            raise Failed('Das OTA-Passwort stimmt nicht.')
        stream(server, hub, image, what)


def stream(server, hub, image, what):
    end = time.monotonic() + 20
    while True:
        server.settimeout(max(0.1, end - time.monotonic()))
        try:
            link, sender = server.accept()
        except socket.timeout:
            raise Failed('Der Hub kommt nicht auf diesen Computer durch. Vermutlich sperrt die Windows-Firewall '
                         'Python: Zugriff für private Netzwerke erlauben und noch einmal versuchen.') from None
        if sender[0] == hub:
            break
        link.close()
    with link:
        link.settimeout(30)
        heard = b''

        def listen():
            nonlocal heard
            data = link.recv(1024)
            heard = (heard + data)[-200:]
            if b'ERROR' in heard:
                raise Failed('Der Hub hat das Update abgelehnt: ' + heard[heard.index(b'ERROR'):].decode('ascii', 'replace'))
            if not data:
                raise Failed('Der Hub hat die Verbindung abgebrochen.')

        shown = -1
        try:
            for at in range(0, len(image), BLOCK):
                link.sendall(image[at:at + BLOCK])
                listen()        # each block is acknowledged
                percent = min(100, (at + BLOCK) * 100 // len(image))
                if percent // 5 != shown // 5 or shown < 0:
                    shown = percent
                    print(f'\r  {what}: {percent:3d} %', end='', flush=True)
            while b'OK' not in heard:
                listen()
        except OSError as error:
            raise Failed(f'Die Übertragung ist abgebrochen ({error}).') from None
        finally:
            print()


def wait_restart(hub, boot):
    print('  Der Hub startet neu. Bis er wieder im WLAN ist, kann es ein paar Minuten dauern ...', flush=True)
    end = time.monotonic() + RESTART_S
    while time.monotonic() < end:
        time.sleep(3)
        now = state(hub)
        if now and now[1] != boot:
            return now
    raise Failed(f'Der Hub hat sich in {RESTART_S // 60} Minuten nicht zurückgemeldet. Kurz vom Strom nehmen und '
                 'seine Seite öffnen. Hilft das nicht, über USB flashen.')


def update_firmware(hub, password, image, version, boot):
    send(hub, password, FIRMWARE, image, 'Firmware')
    now = wait_restart(hub, boot)
    if now[0] == version:
        print(f'  Sie läuft. Noch {SETTLE_S} Sekunden warten, bis der Hub sie endgültig übernimmt ...', flush=True)
        boot = now[1]
        time.sleep(SETTLE_S)
        now = state(hub) or wait_restart(hub, None)
        if now == (version, boot):
            return
    if now[0] == version:
        raise Failed('Der Hub ist mit der neuen Firmware von selbst neu gestartet. Bitte sein Log ansehen.')
    raise Failed(f'Der Hub läuft mit {now[0]} statt mit {version}: Er hat die neue Firmware zurückgenommen.')


def check_pages(hub, image):
    """The files served are those of the image, which holds them in pieces of 251 bytes."""
    for path in ('/app.js', '/lang.js', '/style.css'):
        try:
            data = fetch(hub, path, 10)
        except (OSError, http.client.HTTPException):
            data = b''
        if not data or any(data[at:at + 251] not in image for at in range(0, len(data), 251)):
            raise Failed(f'Der Hub liefert {path} nicht so aus wie in der Datei. Die Webseiten noch einmal übertragen.')


def main():
    for output in (sys.stdout, sys.stderr):
        output.reconfigure(errors='replace')
    args = argparse.ArgumentParser(description='Firmware und Webseiten über WLAN auf den Unsure Hub übertragen.')
    args.add_argument('ordner', type=Path, help='Ordner mit sureflap_hub.bin und sureflap_hub_web.bin')
    args.add_argument('--hub', default='unsure-hub.local', help='Name oder IP-Adresse des Hubs')
    args.add_argument('--nur', choices=['firmware', 'webseiten'], help='nur einen der beiden Teile übertragen')
    args = args.parse_args()

    firmware = pages = version = None
    try:
        if args.nur != 'webseiten':
            firmware = (args.ordner / 'sureflap_hub.bin').read_bytes()
            version = firmware_version(firmware)
        if args.nur != 'firmware':
            pages = (args.ordner / 'sureflap_hub_web.bin').read_bytes()
            if len(pages) != PAGES_SIZE:    # a short file could even be taken for a factory reset
                raise Failed('Die Datei mit den Webseiten hat nicht die richtige Grösse.')
    except OSError as error:
        raise Failed(f'Datei nicht lesbar: {error.filename}') from None
    try:
        hub = socket.gethostbyname(args.hub)
    except OSError:
        raise Failed(f'{args.hub} ist nicht zu finden. Mit --hub die IP-Adresse angeben.') from None
    before = state(hub)
    if not before:
        raise Failed(f'Der Hub antwortet nicht unter http://{hub}/.')

    print(f'Hub:       {hub}, läuft mit {before[0]}')
    if firmware:
        print(f'Firmware:  {version}')
    if pages:
        print('Webseiten: ja')
    print('Die Einstellungen bleiben erhalten. Der Hub startet dabei neu, bitte nicht vom Strom nehmen.\n')
    password = getpass.getpass('OTA-Passwort (die Eingabe bleibt unsichtbar, leer = abbrechen): ')
    if not password:
        raise Failed('Abgebrochen, nichts verändert.')

    if firmware:
        update_firmware(hub, password, firmware, version, before[1])
        before = state(hub) or wait_restart(hub, None)
    if pages:
        send(hub, password, PAGES, pages, 'Webseiten')
        before = wait_restart(hub, before[1])
        check_pages(hub, pages)
    print(f'\nFertig: Der Hub läuft mit {before[0]}.')


if __name__ == '__main__':
    try:
        main()
    except Failed as failure:
        sys.exit(f'\nNicht erledigt: {failure}')
    except KeyboardInterrupt:
        sys.exit('\nAbgebrochen.')
