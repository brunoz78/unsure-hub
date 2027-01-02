# Home Assistant dashboard and automations

The hub creates its entities in Home Assistant by itself, with MQTT Discovery (see [`MQTT_HOME_ASSISTANT.md`](../MQTT_HOME_ASSISTANT.md)). The files of this folder are optional.

## Dashboard view

[`dashboard-view.yaml`](dashboard-view.yaml) is a whole view with photos of the pets, the lock buttons and the state of the flap, in German; [`dashboard-view.en.yaml`](dashboard-view.en.yaml) is the same in English. Take the one matching *Language in Home Assistant* in the settings of the hub. It needs the custom card button-card. The [main README](../README.en.md#ha-dashboard) shows it and tells how to install it.

## Dashboard section

[`dashboard-card.yaml`](dashboard-card.yaml) is a section with the location of the first two pets and the lists correcting it, the lock mode, the curfew, the battery and the last event.

Add its tiles to your dashboard, and change the slot numbers to match your pets. The tiles show the names set on the hub.

## Automations

[`packages/sureflap_local.yaml`](packages/sureflap_local.yaml) holds two automations:

| Automation | Role |
|---|---|
| Cat Flap: Return to Curfew at 18:30 if left Unlocked | safety net, so that a manual `Unlocked` does not leave the flap open overnight |
| Cat Flap: Low Battery Alert | persistent notification when the battery stays below 4.9 V for 2 hours |

Copy the file into the `packages/` directory of your Home Assistant configuration, if packages are enabled, or merge its `automation` block into `configuration.yaml`. Change the time to match your curfew. The file uses the German states; with the hub set to English, write `Unlocked` and `Curfew` instead of `Entsperrt` and `Ausgangssperre`.

## Blueprint: times of its own for each pet

[`ausgang_pro_katze.yaml`](blueprints/automation/ausgang_pro_katze.yaml) keeps a pet indoors outside its own times, by its switch *Indoor only* (*Nur Wohnung*). It works in both languages. The [main README](../README.en.md#ha-pet-times) tells how to import it.
