#!/usr/bin/env bash
# Decodifica os ícones PNG guardados em base64 no repositório
# (o push de arquivos do conector só aceita texto UTF-8).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p android/app/src/main/assets/icons android/app/src/main/res/drawable
for f in android/app/src/main/assets/icons-b64/*.png.b64; do
  base=$(basename "$f" .b64)
  if [ "$base" = "ic_launcher.png" ]; then
    base64 -d "$f" > android/app/src/main/res/drawable/ic_launcher.png
  else
    base64 -d "$f" > "android/app/src/main/assets/icons/$base"
  fi
done
echo "Ícones decodificados."
