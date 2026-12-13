# Version 3 : TLS, droits par compte et réseau de démo

État du projet **après** `outils/activer-tls.sh`, observé avec Wireshark le 13/12/2026.

## Ce qui a changé

| | Version 2 | Version 3 |
|---|---|---|
| Port | 1883, en clair | **8883, TLS 1.2** (1883 fermé) |
| Identité du broker | non vérifiée | certificat signé par une autorité locale, vérifié par la carte et le téléphone |
| Mots de passe | lisibles sur le réseau | chiffrés, et tous changés |
| Droits | identiques pour tous | ACL : `outils/mosquitto.acl` |

La clé de l'autorité (`~/.config/mqtt-lab/ca.key`) ne quitte pas le PC. La carte reçoit le certificat public
dans `secrets.h` et vérifie le nom `mqtt-lab` avant d'envoyer son mot de passe.

## Capture

Fichier : [`captures/mqtt-tls.pcapng`](captures/mqtt-tls.pcapng) (324 paquets, adresses MAC remplacées).
Elle a été faite avec la première autorité, en ECDSA. Les certificats sont passés en RSA ensuite, car
l'application du téléphone refusait l'ECDSA (« OID is not RSA »).

![Connexion TLS de la carte](captures/6-tls-illisible.png)

Chaînes recherchées dans toute la capture : mot de passe de la carte, mot de passe du PC, `lab/esp32`,
`disarm`, `esp32-s3-01` et `essai-1234` : **0 occurrence** pour chacune. Le filtre `mqtt` ne trouve rien.

| Test | Résultat |
|---|---|
| Port 1883 | fermé |
| MQTT en clair sur 8883 | refusé (pas de TLS) |
| Client qui ne connaît pas l'autorité | refusé (`Unknown CA`) |
| `inconnu` sans compte, ou avec `admin` / `essai-1234` | refusé (`not authorised`) |
| Compte `pc` qui publie un faux `state/alarm` | ignoré (ACL) |
| Carte avec une autre autorité dans son firmware | refuse le broker : `X509 - Certificate verification failed` |

## Téléphone

L'application exige trois fichiers en mode mTLS : `mqtt-lab-ca.crt` (CA certificate), `telephone.crt`
et `telephone.key` (`outils/certificat-client.sh telephone`). Le broker n'exige pas encore ce certificat client.

![arm depuis le téléphone](captures/7-demo-arm.jpg)

![disarm pendant une intrusion](captures/8-demo-disarm.jpg)

## Ce qui reste visible

Adresses IP, port 8883, nom `mqtt-lab` (Client Hello), certificat du broker, taille et rythme des paquets.

## Limites

- La carte ne vérifie pas les dates des certificats (pas d'horloge réglée).
- Mot de passe et certificat lisibles dans la flash pour qui a la carte en main.
- Le certificat client du téléphone n'est pas exigé (`require_certificate` non activé).

## Démo hors de chez soi

`bash outils/wifi-demo.sh installer`, puis Upload. Le jour J : `bash outils/wifi-demo.sh on`.
Le PC crée le WiFi `alarme-lab` et garde l'adresse `10.42.0.1`, déjà présente dans le certificat du broker.
