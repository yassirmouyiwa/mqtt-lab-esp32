#!/usr/bin/env bash
# Certificat client signe par la CA du lab, pour les applis qui l'exigent (mTLS).
# Usage : bash outils/certificat-client.sh telephone
# Le broker n'en a pas besoin aujourd'hui : il identifie les clients par compte et mot de passe.
# La cle produite est secrete : a copier sur l'appareil, puis a supprimer du PC.
set -euo pipefail
umask 077

NOM="${1:-}"
[[ "$NOM" =~ ^[a-z0-9-]+$ ]] || { echo "Usage : bash outils/certificat-client.sh telephone"; exit 1; }
CA="${XDG_CONFIG_HOME:-$HOME/.config}/mqtt-lab"
OUT="$HOME/Downloads"
[ -f "$CA/ca.key" ] || { echo "Lancer d'abord : bash outils/activer-tls.sh"; exit 1; }
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT

openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048 -out "$TMP/$NOM.key" 2>/dev/null
openssl req -new -key "$TMP/$NOM.key" -subj "/CN=$NOM" -out "$TMP/$NOM.csr"
printf 'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature,keyEncipherment\nextendedKeyUsage=clientAuth\n' > "$TMP/ext"
openssl x509 -req -in "$TMP/$NOM.csr" -CA "$CA/ca.crt" -CAkey "$CA/ca.key" -set_serial "0x$(openssl rand -hex 8)" \
  -days 825 -sha256 -extfile "$TMP/ext" -out "$TMP/$NOM.crt" 2>/dev/null
openssl verify -CAfile "$CA/ca.crt" -purpose sslclient "$TMP/$NOM.crt" >/dev/null

mkdir -p "$OUT"
install -m 644 "$TMP/$NOM.crt" "$OUT/$NOM.crt"
install -m 600 "$TMP/$NOM.key" "$OUT/$NOM.key"
echo "OK, dans $OUT :"
echo "  $NOM.crt  -> Client certificate"
echo "  $NOM.key  -> Client private key (secret : a supprimer du PC apres la copie)"
echo "  mqtt-lab-ca.crt -> CA certificate"
