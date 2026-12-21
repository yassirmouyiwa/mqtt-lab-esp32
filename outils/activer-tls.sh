#!/usr/bin/env bash
# Passe le broker en TLS (port 8883, le port 1883 est ferme), change les trois mots de passe
# et limite les droits de chaque compte (outils/mosquitto.acl).
# A lancer SANS sudo (il le demande lui-meme) : bash outils/activer-tls.sh
#
# bash outils/activer-tls.sh --certificat
#   refait seulement les certificats (si l'IP du PC change), sans toucher aux mots de passe.
#   Une ancienne autorite ECDSA est remplacee par une autorite RSA, acceptee par tous les telephones.
# Apres chaque passage : Upload sur la carte.
set -euo pipefail
umask 077

case "${1:-}" in
  "") TOUT=1 ;;
  --certificat) TOUT=0 ;;
  *) echo "Usage : bash outils/activer-tls.sh [--certificat]"; exit 1 ;;
esac
[ "$(id -u)" -ne 0 ] || { echo "Lancer ce script sans sudo."; exit 1; }
PROJET="$(cd "$(dirname "$0")/.." && pwd)"
SECRETS="$PROJET/include/secrets.h"
MOSQ=/etc/mosquitto
CONF=$MOSQ/conf.d/lab.conf
CLIENTS="${XDG_CONFIG_HOME:-$HOME/.config}"
CA="$CLIENTS/mqtt-lab"                     # cle privee de l'autorite : hors du projet, jamais dans Git
NOM=mqtt-lab                               # doit rester egal a BROKER_NAME dans mqtt_lab.cpp
POUR_TEL="$HOME/Downloads/mqtt-lab-ca.crt" # copie publique, a installer sur le telephone

[ -f "$SECRETS" ] || { echo "Il manque $SECRETS"; exit 1; }
IP="$(sed -nE 's/^ *#define +BROKER_ADDR +([0-9]+) *, *([0-9]+) *, *([0-9]+) *, *([0-9]+).*/\1.\2.\3.\4/p' "$SECRETS")"
[ -n "$IP" ] || { echo "BROKER_ADDR est introuvable dans secrets.h"; exit 1; }
ip -4 -o addr | grep -qF " $IP/" || { echo "Ce PC n'a pas l'adresse $IP : corriger BROKER_ADDR dans secrets.h"; exit 1; }

if [ "$TOUT" = 1 ]; then
  echo "Choisir un NOUVEAU mot de passe pour le telephone (12 caracteres minimum)."
  echo "Le noter : il ne sera pas affiche."
  while :; do
    read -rsp "Mot de passe : " MDP_TEL; echo
    read -rsp "Encore une fois : " MDP_TEL2; echo
    if [ "$MDP_TEL" != "$MDP_TEL2" ]; then echo "Les deux sont differents : recommencer."
    elif [ "${#MDP_TEL}" -lt 12 ]; then echo "Trop court."
    elif [[ ! "$MDP_TEL" =~ ^[A-Za-z0-9._+=@%-]+$ ]]; then echo "Utiliser des lettres sans accent, des chiffres et . _ + = @ % -"
    else break; fi
  done
  MDP_CARTE="$(openssl rand -hex 16)"
  MDP_PC="$(openssl rand -hex 16)"
else
  [ -f "$CLIENTS/mosquitto_pub" ] || { echo "Lancer d'abord le script sans option."; exit 1; }
  MDP_CARTE="$(sed -nE 's/^ *#define +MQTT_PASS +"(.*)"/\1/p' "$SECRETS")"
  [ -n "$MDP_CARTE" ] || { echo "MQTT_PASS est introuvable dans secrets.h"; exit 1; }
fi
sudo -v
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT

# 1. Certificats RSA : une autorite locale (CA) signe le certificat du broker
mkdir -p "$CA"
NOUVELLE_CA=0
if [ -f "$CA/ca.key" ] && ! openssl pkey -in "$CA/ca.key" -noout -text 2>/dev/null | grep -q '^Private-Key: ([0-9]* bit, 2 primes)'; then
  mv "$CA/ca.key" "$CA/ca.key.ancienne"; mv "$CA/ca.crt" "$CA/ca.crt.ancienne"   # ECDSA : remplacee
fi
if [ ! -f "$CA/ca.key" ]; then
  NOUVELLE_CA=1
  openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:3072 -out "$CA/ca.key" 2>/dev/null
  openssl req -x509 -new -key "$CA/ca.key" -sha256 -days 3650 -subj "/CN=CA mqtt-lab" \
    -addext "basicConstraints=critical,CA:TRUE,pathlen:0" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" -out "$CA/ca.crt"
fi
openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048 -out "$TMP/broker.key" 2>/dev/null
openssl req -new -key "$TMP/broker.key" -subj "/CN=$NOM" -out "$TMP/broker.csr"
cat > "$TMP/ext" <<EOF
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature,keyEncipherment
extendedKeyUsage=serverAuth
subjectAltName=DNS:$NOM,DNS:localhost,IP:127.0.0.1,IP:10.42.0.1$( [ "$IP" = 10.42.0.1 ] || echo ",IP:$IP" )
EOF
openssl x509 -req -in "$TMP/broker.csr" -CA "$CA/ca.crt" -CAkey "$CA/ca.key" -set_serial "0x$(openssl rand -hex 8)" \
  -days 825 -sha256 -extfile "$TMP/ext" -out "$TMP/broker.crt" 2>/dev/null
openssl verify -CAfile "$CA/ca.crt" "$TMP/broker.crt" >/dev/null

# 2. Broker
mkdir "$TMP/clients"
if [ "$TOUT" = 1 ]; then
  printf 'esp32:%s\npc:%s\ntelephone:%s\n' "$MDP_CARTE" "$MDP_PC" "$MDP_TEL" > "$TMP/passwd"
  mosquitto_passwd -U "$TMP/passwd"        # remplace les mots de passe par leur empreinte
  cat > "$TMP/lab.conf" <<EOF
listener 8883
certfile $MOSQ/certs/broker.crt
keyfile $MOSQ/certs/broker.key
allow_anonymous false
password_file $MOSQ/passwd
acl_file $MOSQ/acl
EOF
  # Options du PC : mosquitto_pub et mosquitto_sub lisent ces fichiers tout seuls
  for f in mosquitto_pub mosquitto_sub; do
    printf -- '-p 8883\n--cafile %s\n-u pc\n-P %s\n' "$CA/ca.crt" "$MDP_PC" > "$TMP/clients/$f"
  done
else
  cp "$CLIENTS/mosquitto_pub" "$TMP/clients/"
fi

FICHIERS=("$CONF" "$MOSQ/passwd" "$MOSQ/acl" "$MOSQ/certs/broker.key" "$MOSQ/certs/broker.crt")
for f in "${FICHIERS[@]}"; do [ ! -f "$f" ] || sudo cp -p "$f" "$f.avant-tls"; done
annuler() {
  echo "Echec : retour a l'ancienne configuration."
  for f in "${FICHIERS[@]}"; do [ ! -f "$f.avant-tls" ] || sudo mv "$f.avant-tls" "$f"; done
  if [ -f "$CA/ca.key.ancienne" ]; then
    mv "$CA/ca.key.ancienne" "$CA/ca.key"; mv "$CA/ca.crt.ancienne" "$CA/ca.crt"
  fi
  sudo systemctl restart mosquitto
  exit 1
}
installer_comptes() {
  sudo install -o root -g mosquitto -m 640 "$TMP/passwd"                  "$MOSQ/passwd" &&
  sudo install -o root -g mosquitto -m 640 "$PROJET/outils/mosquitto.acl" "$MOSQ/acl" &&
  sudo install -o root -g root      -m 644 "$TMP/lab.conf"                "$CONF"
}
{ { [ "$TOUT" = 0 ] || installer_comptes; } &&
  sudo install -o root -g mosquitto -m 640 "$TMP/broker.key" "$MOSQ/certs/broker.key" &&
  sudo install -o root -g root      -m 644 "$TMP/broker.crt" "$MOSQ/certs/broker.crt" &&
  sudo systemctl restart mosquitto && sleep 1; } || annuler
# Vraie connexion de test : certificat, nom, mot de passe
XDG_CONFIG_HOME="$TMP/clients" mosquitto_pub -h "$IP" -t lab/esp32/cmd/test-tls -n || annuler
for f in "${FICHIERS[@]}"; do sudo rm -f "$f.avant-tls"; done
rm -f "$CA/ca.key.ancienne" "$CA/ca.crt.ancienne"

# 3. PC
[ "$TOUT" = 0 ] || cp "$TMP/clients/mosquitto_pub" "$TMP/clients/mosquitto_sub" "$CLIENTS/"
mkdir -p "$(dirname "$POUR_TEL")"
install -m 644 "$CA/ca.crt" "$POUR_TEL"

# 4. Carte : identifiants et certificat de la CA (public)
sed -E '/^ *#define +MQTT_(USER|PASS)/d; /^\/\/ >>> TLS/,/^\/\/ <<< TLS/d' "$SECRETS" > "$TMP/secrets.h"
{
  echo '// >>> TLS (genere par outils/activer-tls.sh)'
  echo '#define MQTT_USER "esp32"'
  echo "#define MQTT_PASS \"$MDP_CARTE\""
  echo '#define MQTT_CA_CERT \'
  sed 's/.*/  "&\\n" \\/' "$CA/ca.crt"
  echo '  ""'
  echo '// <<< TLS'
} >> "$TMP/secrets.h"
cp "$TMP/secrets.h" "$SECRETS"

echo
if [ "$TOUT" = 1 ]; then
  echo "OK : le broker n'accepte plus que TLS, sur le port 8883."
else
  echo "OK : certificat du broker renouvele pour $IP."
fi
echo "1. Envoyer le code sur la carte (Upload) : d'ici la, elle est hors ligne."
if [ "$TOUT" = 1 ] || [ "$NOUVELLE_CA" = 1 ]; then
  echo "2. Telephone : installer ce certificat (l'ancien ne marche plus) :"
  echo "   $POUR_TEL"
fi
