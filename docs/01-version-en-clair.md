# Version 1 : MQTT en clair, sans authentification

État du projet **avant** la sécurisation, observé avec Wireshark le 12/12/2026.
Capture réalisée sur mon propre réseau et mes propres appareils.

## Montage observé

| Rôle | Adresse | Détail |
|---|---|---|
| Station d'alarme (ESP32-S3) | 192.168.1.185 | client `esp32-s3-01` |
| Broker Mosquitto 2.1.2 (PC) | 192.168.1.107 | port TCP 1883 |
| Client de test | 192.168.1.107 | client `inconnu`, lancé depuis le PC, sans identifiants |

Configuration du broker (`/etc/mosquitto/conf.d/lab.conf`) :

```
listener 1883
allow_anonymous true
```

## Scénario

| Temps | Paquet | Événement |
|---|---|---|
| 9,69 s | 16 | L'ESP32 se connecte au broker |
| 19,16 s | 76 | `inconnu` envoie `arm` |
| 24,31 s | 116 | La station est armée (délai de 5 s) |
| 25,13 s | 118 | Intrusion détectée par l'ultrason à 9 cm |
| 29,17 s | 145 | `inconnu` envoie `disarm` |
| 29,33 s | 153 | **La station se désarme** |

Fichier : [`captures/mqtt-en-clair.pcapng`](captures/mqtt-en-clair.pcapng) (224 paquets). Il ne contient
que les échanges entre la station, le broker et le client de test ; le reste du trafic a été retiré et les adresses MAC remplacées.
Mon téléphone était aussi abonné à tous les topics, lui non plus sans mot de passe.

## Constat 1 : aucune authentification

Filtre : `mqtt.msgtype==1 || mqtt.msgtype==2`

![Connexions sans mot de passe](captures/1-connexion-sans-mot-de-passe.png)

Ni la station ni `inconnu` n'envoient de mot de passe (`Not set`). Détail du paquet 16 :

```
Connect Flags: 0x26
    0... .... = User Name Flag: Not set
    .0.. .... = Password Flag: Not set
Client ID: esp32-s3-01
```

Le broker accepte quand même tout le monde : il répond `20 02 00 00`, code 0, « connexion acceptée ».

## Constat 2 : n'importe qui peut désarmer l'alarme

Filtre : `tcp.stream==3 && mqtt`

![Désarmement par un inconnu](captures/2-desarmement-par-un-inconnu.png)

Trois messages suffisent : connexion, `disarm`, déconnexion. La station obéit en 0,16 s,
alors que la sirène sonnait.

```sh
mosquitto_pub -i inconnu -h 192.168.1.107 -t lab/esp32/cmd/alarm -m disarm
```

## Constat 3 : tout est lisible sur le réseau

Filtre : `mqtt.topic contains "alarm" || mqtt.topic contains "event"`

![Commandes et états lisibles](captures/3-evenement-lisible.png)

Aucun chiffrement : topics, commandes et états apparaissent tels quels. Contenu brut du `disarm`
(*Suivre > Flux TCP*) :

```
30 1b 00 13 6c 61 62 2f  65 73 70 33 32 2f 63 6d   0...lab/esp32/cm
64 2f 61 6c 61 72 6d 64  69 73 61 72 6d            d/alarmdisarm
```

L'événement d'intrusion (paquet 118) :

```json
{"type":"intrusion","source":"distance","distance_cm":9}
```

Quelqu'un qui écoute sait donc si l'alarme est armée, et à quel moment elle se déclenche.

## Bilan

| Propriété | Version 1 | Conséquence |
|---|---|---|
| Authentification | ❌ | N'importe quel appareil du réseau peut se connecter |
| Autorisation | ❌ | Tout client peut publier des commandes et lire tous les topics |
| Confidentialité | ❌ | Commandes et états lisibles avec Wireshark |
| Intégrité | ❌ | Un message peut être modifié en route sans être détecté |

## Corrections prévues

| Étape | Corrige | Ne corrige pas |
|---|---|---|
| 2. Comptes et mots de passe ([détails](02-mots-de-passe.md)) | Constats 1 et 2 | Le mot de passe passe **en clair** dans le paquet CONNECT |
| 3. TLS (port 8883) | Constat 3, et protège le mot de passe | |

## Refaire la capture

```sh
wireshark -k -i any -f "tcp port 1883"
```

Redémarrer la carte (bouton RST) pour voir sa connexion, puis envoyer `arm` et `disarm`.
