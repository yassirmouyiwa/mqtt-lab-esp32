# Version 2 : comptes et mots de passe

État du projet **après** l'ajout des comptes (script `securiser-mqtt.sh`, remplacé depuis par `outils/activer-tls.sh`), observé avec Wireshark le 13/12/2026.
Le réseau et les appareils sont les mêmes que dans la [version 1](01-version-en-clair.md).

## Ce qui a changé

```
listener 1883
allow_anonymous false
password_file /etc/mosquitto/passwd
```

Chaque client a son compte : `esp32`, `pc` et `telephone`. Mosquitto ne garde que l'empreinte des mots de passe.

Le téléphone utilise le compte `telephone`, saisi dans l'application MQTT :

![Compte du téléphone](captures/5-compte-telephone.png)

## Scénario

| Temps | Paquet | Événement | Réponse du broker |
|---|---|---|---|
| 9,44 s | 16 | L'ESP32 se connecte avec le compte `esp32` | acceptée (code 0) |
| 18,76 s | 80 | `inconnu`, sans identifiants, veut envoyer `disarm` | **refusée (code 5)** |
| 18,76 s | 91 | `inconnu` essaie `admin` / `essai-1234` | **refusée (code 5)** |
| 18,77 s | 102 | Le PC se connecte avec le compte `pc` et envoie `arm` | acceptée |
| 19,78 s | 127 | `inconnu` tente `disarm` pendant l'armement | **refusée (code 5)** |
| 20,79 s | 141 | Le PC envoie `disarm`, la station se désarme | acceptée |

Fichier : [`captures/mqtt-mot-de-passe.pcapng`](captures/mqtt-mot-de-passe.pcapng) (249 paquets).
Les vrais mots de passe y sont remplacés par `MOT-DE-PASSE-MASQUE`, et les adresses MAC par des adresses fictives.
Le faux mot de passe `essai-1234` est resté tel quel.

## Constat 1 : l'inconnu est refusé

Filtre : `mqtt.msgtype==1 || mqtt.msgtype==2`

![Comptes acceptés et refusés](captures/4-comptes-acceptes-et-refuses.png)

Le broker répond `20 02 00 05` : code 5, « non autorisé ». La connexion s'arrête là, et `disarm` n'est jamais transmis.

## Constat 2 : le mot de passe se lit sur le réseau

Paquet 16, envoyé par la carte en WiFi :

```
Connect Flags: 0xe6
    1... .... = User Name Flag: Set
    .1.. .... = Password Flag: Set
User Name: esp32
Password: MOT-DE-PASSE-MASQUE*************
```

À la place du masque, la capture d'origine contenait le **vrai mot de passe**, en toutes lettres.
Sa longueur n'y change rien : il suffit de le copier pour se connecter à la place de la carte.

La capture est faite sur le PC du broker. Le chiffrement du WiFi arrête quelqu'un qui n'a pas accès au réseau,
mais pas un appareil déjà connecté qui parvient à intercepter le trafic.

## Constat 3 : tous les comptes ont les mêmes droits

Aucune ACL n'est configurée. Le compte `telephone` peut tout lire et tout commander, et même publier de faux états.

## Bilan

| Propriété | Version 1 | Version 2 |
|---|---|---|
| Authentification | ❌ | ⚠️ présente, mais le mot de passe peut être intercepté |
| Autorisation | ❌ | ❌ tous les comptes ont les mêmes droits |
| Confidentialité | ❌ | ❌ |
| Intégrité | ❌ | ❌ |

## Étape suivante

TLS sur le port 8883 pour chiffrer toute la connexion, mot de passe compris. Il faudra ensuite **changer les mots de passe**,
puisqu'ils ont déjà circulé en clair, et ajouter des ACL.
