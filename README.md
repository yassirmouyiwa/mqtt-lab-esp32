# mqtt-lab-esp32

Station d'alarme connectée sur ESP32-S3 : détection par ultrason et infrarouge, écran LCD,
buzzer et LED, pilotable en MQTT. L'alarme continue de fonctionner sans WiFi ni broker.

## Utilisation

La station se pilote en MQTT depuis le PC :

```sh
mosquitto_pub -h localhost -t lab/esp32/cmd/alarm -m arm      # armer
mosquitto_pub -h localhost -t lab/esp32/cmd/alarm -m disarm   # désarmer / arrêter l'alarme
```

Sans réseau, le bouton RST de l'ESP32 arrête l'alarme (la station redémarre désarmée).

Après l'armement, 5 s pour s'éloigner. L'alarme se déclenche après 3 mesures consécutives
sous le seuil (ou 3 détections IR) et reste active jusqu'au désarmement.

LED verte : désarmée. Jaune : armement (clignote) ou armée (fixe). Rouge clignotante : intrusion.

## Câblage

**Coupe l'alimentation pendant le câblage. Toutes les masses (GND) sont reliées ensemble.**

| Composant | Branchement |
|---|---|
| LED | GPIO 5 (MQTT, bleue), 14 (verte), 12 (jaune), 13 (rouge) → résistance 220-330 Ω → LED → GND |
| Joystick (optionnel, désactivé) | **+5V → 3V3** (pas 5 V), GND, VRx → 4, VRy → 7, SW → 6 |
| HC-SR04 | VCC → **3V3**, GND, TRIG → 15, ECHO → 16 |
| Module IR | VCC → 3V3, GND, OUT → 17 |
| Buzzer | + → résistance ~100-220 Ω → 18, − → GND |
| LCD (module I2C au dos) | GND, VCC → 3V3, SDA et SCL → deux broches parmi 8, 9, 10, 11 (détectées) |

> Le HC-SR04 de ce montage fonctionne en 3,3 V. Un modèle qui exige du 5 V sort du 5 V sur ECHO,
> que l'ESP32-S3 ne supporte pas : il faut alors un pont diviseur.
> `ECHO ── 1 kΩ ──┬── GPIO 16` puis `┴── 2 kΩ ── GND` (toute paire de rapport 1:2 convient).

Laisse le cavalier sur les 2 broches de l'autre côté du module : il alimente le rétroéclairage.
Le contraste se règle avec la vis bleue au dos. Si le LCD n'est pas trouvé, le moniteur série
indique sur quelles broches ses fils sont vus, à chaque changement.

Un composant pas encore câblé se désactive dans
`include/config.h` (`HAS_JOYSTICK 0`, etc.), où se trouvent aussi toutes les broches.

## Installation

```sh
cp include/secrets.h.example include/secrets.h   # puis WiFi et IP du PC
pio run -t upload && pio device monitor
pio test -e native                               # tests de la logique, sans carte
```

`pio` est dans `~/.platformio/penv/bin/` s'il n'est pas dans le PATH.

## Topics MQTT

| Topic (`lab/esp32/…`) | Contenu |
|---|---|
| `cmd/alarm` | `arm`, `disarm` |
| `cmd/threshold` | seuil en cm |
| `cmd/message` | texte affiché 10 s sur le LCD (32 caractères, sans accents) |
| `cmd/led` | `on`, `off` |
| `state/alarm` (retained) | `disarmed`, `arming`, `armed`, `triggered` |
| `state/threshold`, `state/led` (retained) | valeur courante |
| `state/online` (retained) | `1`, ou `0` publié par le broker si la carte disparaît |
| `event` | `{"type":"intrusion","source":"distance","distance_cm":23}` |
| `distance` (-1 = pas d'écho), `ir`, `uptime`, `rssi`, `heap` | télémétrie |

```sh
mosquitto_sub -h localhost -v -t 'lab/esp32/#'
mosquitto_pub -h localhost -t lab/esp32/cmd/alarm -m arm
```

Ne publie pas les commandes avec `-r` : le broker les rejouerait à chaque reconnexion.

## Limites

- Sans authentification sur Mosquitto, n'importe qui sur le réseau peut désarmer l'alarme.
  `bash outils/securiser-mqtt.sh` l'active (puis Upload) ; le trafic reste en clair (pas de TLS).
- Après une coupure de courant, la station redémarre désarmée, avec le seuil par défaut.
