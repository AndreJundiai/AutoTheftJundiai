#!/usr/bin/env bash
# Monta o APK do jogo (sem Gradle): aapt2 (manifesto, ícone, assets) + libatj.so + zipalign + apksigner.
# Uso: empacotar.sh <libatj.so de 64 bits> <saida.apk> [versionCode] [libatj.so de 32 bits]
# O Android instala só a do aparelho: a de 32 bits é para os celulares baratos com Android 8 a 10 em 32 bits.
# Assinatura: KS (keystore), KS_PASS e KS_ALIAS no ambiente (o CI usa os segredos do repositório ou a chave de debug).
set -euo pipefail
RAIZ=$(cd "$(dirname "$0")/../.." && pwd)
SO=$1; SAIDA=$2; VC=${3:-1}; SO32=${4:-}
SDK=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}
[ -n "$SDK" ] || { echo "defina ANDROID_HOME (SDK do Android)"; exit 1; }
BT=$(ls -d "$SDK"/build-tools/* | sort -V | tail -1)
API=$(ls "$SDK/platforms" | sed -n 's/^android-\([0-9][0-9]*\)$/\1/p' | sort -n | tail -1)
JAR="$SDK/platforms/android-$API/android.jar"
NDK=${ANDROID_NDK:-${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:-}}}
echo "build-tools: $BT · android.jar: API $API · NDK: $NDK"

T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/res/mipmap-xxxhdpi" "$T/assets/models" "$T/apk/lib/arm64-v8a"
# ícone e dados do jogo (os mesmos do pacote de PC)
cp "$RAIZ/public/icons/icon-192.png" "$T/res/mipmap-xxxhdpi/icone.png"
cp -r "$RAIZ/public/models/nathan" "$RAIZ/public/models/pessoas" "$RAIZ/cpp/data/models/carros" "$RAIZ/cpp/data/models/rua" "$T/assets/models/"
cp "$RAIZ/src/map/LugaresJundiai.json" "$RAIZ/src/map/interiores.json" "$RAIZ/src/map/parques.json" "$RAIZ/src/npcs/profissoes.json" "$RAIZ/cpp/data/missoes.lua" "$RAIZ/cpp/data/noticias.json" "$RAIZ/cpp/data/mapa.json" "$RAIZ/cpp/data/economia.json" "$RAIZ/cpp/data/imoveis.json" "$RAIZ/cpp/data/quedas.json" "$RAIZ/cpp/data/claudio.json" "$RAIZ/cpp/data/trabalhos.json" "$RAIZ/cpp/data/visual.json" "$RAIZ/cpp/data/igreja.json" "$RAIZ/cpp/data/shoppings.json" "$RAIZ/cpp/data/aeroporto.json" "$RAIZ/cpp/data/celular.json" "$RAIZ/cpp/data/viagem.json" "$T/assets/"
cp -r "$RAIZ/cpp/data/fonts" "$RAIZ/cpp/data/fofoca" "$RAIZ/cpp/data/materiais" "$RAIZ/cpp/data/radio" "$RAIZ/cpp/data/cidades" "$RAIZ/cpp/data/efeitos" "$RAIZ/cpp/data/textos" "$RAIZ/cpp/data/cinema" "$T/assets/"

"$BT/aapt2" compile --dir "$T/res" -o "$T/res.zip"
"$BT/aapt2" link -o "$T/base.apk" -I "$JAR" --manifest "$RAIZ/cpp/android/AndroidManifest.xml" -A "$T/assets" "$T/res.zip" \
  --min-sdk-version 26 --target-sdk-version "$API" --version-code "$VC" --version-name "1.0.$VC"

# biblioteca do jogo, sem símbolos de depuração
STRIP=$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip 2>/dev/null | head -1 || true)
cp "$SO" "$T/apk/lib/arm64-v8a/libatj.so"
if [ -n "$SO32" ]; then mkdir -p "$T/apk/lib/armeabi-v7a"; cp "$SO32" "$T/apk/lib/armeabi-v7a/libatj.so"; fi
if [ -n "$STRIP" ]; then for l in "$T"/apk/lib/*/libatj.so; do "$STRIP" --strip-unneeded "$l"; done; fi
(cd "$T/apk" && zip -q -r "$T/base.apk" lib)

"$BT/zipalign" -f -p 4 "$T/base.apk" "$T/alinhado.apk"
"$BT/apksigner" sign --ks "$KS" --ks-pass env:KS_PASS --key-pass env:KS_PASS --ks-key-alias "$KS_ALIAS" --out "$SAIDA" "$T/alinhado.apk"
"$BT/apksigner" verify "$SAIDA"
ls -la "$SAIDA"
