#!/usr/bin/env bash
# Active l'authentification sur Mosquitto : un compte pour la carte, le PC et le telephone.
# A lancer SANS sudo (il le demande lui-meme) : bash outils/securiser-mqtt.sh
# Les mots de passe sont generes au hasard. Seul celui du telephone est affiche, car il
# faut le recopier dans son appli MQTT.
set -euo pipefail
umask 077

[ "$(id -u)" -ne 0 ] || { echo "Lance ce script sans sudo."; exit 1; }
PROJET="$(cd "$(dirname "$0")/.." && pwd)"
SECRETS="$PROJET/include/secrets.h"
CONF=/etc/mosquitto/conf.d/lab.conf
PASSWD=/etc/mosquitto/passwd
CLIENTS="${XDG_CONFIG_HOME:-$HOME/.config}"

[ -f "$SECRETS" ] || { echo "Il manque $SECRETS"; exit 1; }
if grep -qE '^ *#define MQTT_USER' "$SECRETS"; then
  echo "MQTT_USER est deja defini dans secrets.h : rien a faire."; exit 1
fi
for f in mosquitto_pub mosquitto_sub; do
  [ ! -e "$CLIENTS/$f" ] || { echo "$CLIENTS/$f existe deja, je ne l'ecrase pas."; exit 1; }
done
sudo -v

MDP_CARTE="$(openssl rand -hex 16)"
MDP_PC="$(openssl rand -hex 16)"
MDP_TEL="$(openssl rand -hex 6)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT

# 1. Broker
printf 'esp32:%s\npc:%s\ntelephone:%s\n' "$MDP_CARTE" "$MDP_PC" "$MDP_TEL" > "$TMP/passwd"
mosquitto_passwd -U "$TMP/passwd"          # remplace les mots de passe par leur empreinte
printf 'listener 1883\nallow_anonymous false\npassword_file %s\n' "$PASSWD" > "$TMP/lab.conf"

[ ! -f "$CONF" ] || sudo cp -p "$CONF" "$CONF.avant-mdp"
sudo install -o root -g mosquitto -m 640 "$TMP/passwd" "$PASSWD"
sudo install -o root -g root -m 644 "$TMP/lab.conf" "$CONF"
if ! sudo systemctl restart mosquitto || ! sleep 1 || ! systemctl is-active -q mosquitto; then
  echo "Mosquitto refuse la nouvelle configuration : je remets l'ancienne."
  if [ -f "$CONF.avant-mdp" ]; then sudo cp -p "$CONF.avant-mdp" "$CONF"; else sudo rm "$CONF"; fi
  sudo systemctl restart mosquitto
  exit 1
fi

# 2. PC : mosquitto_pub et mosquitto_sub lisent ces fichiers tout seuls
mkdir -p "$CLIENTS"
for f in mosquitto_pub mosquitto_sub; do
  printf -- '-u pc\n-P %s\n' "$MDP_PC" > "$CLIENTS/$f"
done

# 3. Carte
printf '\n#define MQTT_USER "esp32"\n#define MQTT_PASS "%s"\n' "$MDP_CARTE" >> "$SECRETS"

echo "OK. Il reste a envoyer le code sur la carte (Upload) : d'ici la, elle est refusee."
echo
echo "A saisir dans l'appli MQTT du telephone (note-le, il ne sera plus affiche) :"
echo "  utilisateur : telephone"
echo "  mot de passe : $MDP_TEL"
