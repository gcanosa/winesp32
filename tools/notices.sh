#!/bin/sh
# Writes THIRD_PARTY_NOTICES.md: the license texts of everything linked into the firmware (ESP-IDF, managed
# components, fonts) for the release files. Needs IDF_PATH and a build (managed_components/). Used by release.yml.
set -e
cd "$(dirname "$0")/.."
section() { printf '\n---\n\n## %s\n\n```\n' "$1"; cat "$2"; printf '\n```\n'; }
{
    echo "# Third-party notices"
    echo
    echo "winesp32 firmware ${1:-} bundles the software below. Fonts: Montserrat (SIL OFL 1.1, text below), unscii-8"
    echo "(public domain, http://viznut.fi/unscii/), two Font Awesome 5 Free glyphs (SIL OFL 1.1),"
    echo "Fusion Pixel Font 12 px (SIL OFL 1.1; built on Ark Pixel, Cubic 11 and Galmuri, texts below)."
    echo
    echo "This software is based in part on the work of the Independent JPEG Group (libjpeg-turbo, NASA screensaver)."
    section "winesp32" LICENSE
    section "Fonts (SIL Open Font License 1.1)" fonts/OFL.txt
    for f in fonts/fusion-pixel/*; do section "Fusion Pixel Font: ${f##*/}" "$f"; done
    section "ESP-IDF" "$IDF_PATH/LICENSE"
    [ -f "$IDF_PATH/docs/en/COPYRIGHT.rst" ] && section "ESP-IDF bundled third-party software" "$IDF_PATH/docs/en/COPYRIGHT.rst"
    find managed_components -maxdepth 4 -iname 'licen[cs]e*' -not -path '*/test*' -not -path '*/examples/*' -not -name '*.rtf' | sort |
        while read -r f; do section "${f#managed_components/}" "$f"; done
    ijg=managed_components/espressif__libjpeg-turbo/libjpeg-turbo/README.ijg
    [ -f "$ijg" ] && section "libjpeg (Independent JPEG Group)" "$ijg"
} > THIRD_PARTY_NOTICES.md
echo "THIRD_PARTY_NOTICES.md: $(wc -c < THIRD_PARTY_NOTICES.md) bytes"
