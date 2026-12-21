#!/usr/bin/env bash
# Reseau autonome pour la demo : le PC cree son propre WiFi "alarme-lab" (PC = 10.42.0.1).
#   installer : une seule fois. Cree le WiFi, adapte secrets.h et le certificat, puis faire Upload
#   on / off  : allume le WiFi de demo / revient au WiFi habituel
#   etat      : qui est connecte ?
# Attention : pas d'Internet par WiFi sur le PC tant que le WiFi de demo est allume.
set -euo pipefail
umask 077

NOM=alarme-lab
IP=10.42.0.1
PROJET="$(cd "$(dirname "$0")/.." && pwd)"
SECRETS="$PROJET/include/secrets.h"
SAUVE="${XDG_CONFIG_HOME:-$HOME/.config}/mqtt-lab/wifi-maison.txt"

[ "$(id -u)" -ne 0 ] || { echo "Lancer ce script sans sudo."; exit 1; }

existe() { nmcli -g NAME con show | grep -qxF "$NOM"; }
carte_wifi() { nmcli -t -f DEVICE,TYPE dev | sed -n 's/:wifi$//p' | head -1; }

allumer() {
  nmcli con up "$NOM" >/dev/null || return 1
  for _ in 1 2 3 4 5; do ip -4 -o addr | grep -qF " $IP/" && return 0; sleep 1; done
  return 1
}
eteindre() {
  nmcli con down "$NOM" >/dev/null 2>&1 || true
  nmcli dev connect "$(carte_wifi)" >/dev/null 2>&1 || echo "Choisir le WiFi habituel dans le menu reseau."
}
acces() {
  echo "WiFi         : $NOM"
  echo "Mot de passe : $(nmcli -s -g 802-11-wireless-security.psk con show "$NOM")"
}

case "${1:-}" in
  installer)
    [ -f "$SECRETS" ] || { echo "Il manque $SECRETS"; exit 1; }
    grep -q '^#define MQTT_CA_CERT' "$SECRETS" || { echo "Lancer d'abord : bash outils/activer-tls.sh"; exit 1; }
    sudo -v
    if ! existe; then
      nmcli con add type wifi ifname "$(carte_wifi)" con-name "$NOM" autoconnect no ssid "$NOM" \
        802-11-wireless.mode ap 802-11-wireless.band bg 802-11-wireless.channel 6 \
        802-11-wireless-security.key-mgmt wpa-psk 802-11-wireless-security.proto rsn \
        802-11-wireless-security.pairwise ccmp 802-11-wireless-security.group ccmp \
        802-11-wireless-security.pmf disable 802-11-wireless-security.psk "$(openssl rand -hex 6)" \
        ipv4.method shared ipv4.addresses "$IP/24" ipv6.method disabled >/dev/null
    fi
    echo "Allumage du WiFi $NOM (Internet est coupe)..."
    allumer || { echo "Le WiFi ne demarre pas : rien d'autre n'a ete change."; eteindre; exit 1; }

    PSK="$(nmcli -s -g 802-11-wireless-security.psk con show "$NOM")"
    AVANT="$(mktemp)"; trap 'rm -f "$AVANT"' EXIT
    cp "$SECRETS" "$AVANT"
    if ! grep -qF "\"$NOM\"" "$SECRETS"; then   # garde les reglages de la maison, hors de Git
      grep -E '^ *#define +(WIFI_SSID|WIFI_PASS|BROKER_ADDR)' "$SECRETS" > "$SAUVE"
    fi
    sed -i -E "s/^ *#define +WIFI_SSID .*/#define WIFI_SSID   \"$NOM\"/
               s/^ *#define +WIFI_PASS .*/#define WIFI_PASS   \"$PSK\"/
               s/^ *#define +BROKER_ADDR .*/#define BROKER_ADDR ${IP//./, }/" "$SECRETS"
    if ! bash "$PROJET/outils/activer-tls.sh" --certificat; then
      cp "$AVANT" "$SECRETS"; eteindre
      echo "Echec : secrets.h et le WiFi habituel sont remis."; exit 1
    fi
    echo; acces; echo
    echo "Maintenant : Upload sur la carte, puis  bash outils/wifi-demo.sh etat" ;;
  on)
    existe || { echo "Lancer d'abord : bash outils/wifi-demo.sh installer"; exit 1; }
    allumer || { echo "Le WiFi ne demarre pas."; exit 1; }
    systemctl is-active -q mosquitto || echo "Le broker est arrete : sudo systemctl start mosquitto"
    acces ;;
  off)
    eteindre; echo "WiFi $NOM eteint." ;;
  etat)
    if ip -4 -o addr | grep -qF " $IP/"; then
      echo "WiFi $NOM : allume"
      echo "Appareils sur le WiFi :"
      ip neigh show dev "$(carte_wifi)" | awk '/^10\.42\.0\./ && !/FAILED|INCOMPLETE/ {print "  " $1}' | grep . || echo "  aucun"
    else
      echo "WiFi $NOM : eteint (le PC est sur son WiFi habituel)"
    fi
    if [ "$(mosquitto_sub -h localhost -t lab/esp32/state/online -C 1 -W 3 2>/dev/null)" = 1 ]
    then echo "Carte : connectee au broker"; else echo "Carte : hors ligne"; fi
    echo "Clients MQTT connectes (hors PC), un par ligne :"
    ss -Htn state established '( sport = :8883 )' | awk '{split($4, a, ":"); print "  " a[1]}' \
      | grep -v '127.0.0.1\|\[::1\]' | sort | uniq -c | awk '{print "  " $2 ($1 > 1 ? " (" $1 " connexions)" : "")}' | grep . || echo "  aucun" ;;
  *) echo "Usage : bash outils/wifi-demo.sh installer | on | off | etat"; exit 1 ;;
esac
