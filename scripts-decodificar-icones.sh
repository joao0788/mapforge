#!/usr/bin/env bash
# Decodifica os ícones PNG guardados em base64 no repositório
# (o push de arquivos do conector só aceita texto UTF-8).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p android/app/src/main/assets/icons android/app/src/main/res/drawable
for f in android/app/src/main/assets/icons-b64/*.png.b64; do
  base64 -d "$f" > "android/app/src/main/assets/icons/$(basename "$f" .b64)"
done
base64 -d android/app/src/main/res/drawable/ic_launcher.png.b64 \
  > android/app/src/main/res/drawable/ic_launcher.png
echo "Ícones decodificados."
