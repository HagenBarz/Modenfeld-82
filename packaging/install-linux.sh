#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VST3_DIR="${HOME}/.vst3"
LV2_DIR="${HOME}/.lv2"
BIN_DIR="${HOME}/.local/bin"

if [[ "${1:-}" == "--uninstall" ]]; then
    echo "Removing Modenfeld '82 user installation..."
    rm -rf "${VST3_DIR}/Modenfeld 82.vst3"
    rm -rf "${LV2_DIR}/Modenfeld 82.lv2"
    rm -f  "${BIN_DIR}/Modenfeld 82"
    echo "Done."
    exit 0
fi

echo "Installing Modenfeld '82 (Linux x86_64)..."
mkdir -p "${VST3_DIR}" "${LV2_DIR}" "${BIN_DIR}"

rm -rf "${VST3_DIR}/Modenfeld 82.vst3"
cp -a "${SCRIPT_DIR}/VST3/Modenfeld 82.vst3" "${VST3_DIR}/"

rm -rf "${LV2_DIR}/Modenfeld 82.lv2"
cp -a "${SCRIPT_DIR}/LV2/Modenfeld 82.lv2" "${LV2_DIR}/"

cp -a "${SCRIPT_DIR}/Standalone/Modenfeld 82" "${BIN_DIR}/Modenfeld 82"
chmod +x "${BIN_DIR}/Modenfeld 82"

echo "Installed:"
echo "  VST3:       ${VST3_DIR}/Modenfeld 82.vst3"
echo "  LV2:        ${LV2_DIR}/Modenfeld 82.lv2"
echo "  Standalone: ${BIN_DIR}/Modenfeld 82"
echo ""
echo "Factory XML presets are created automatically on first launch in:"
echo "  ${HOME}/.config/Haba the Jut/Modenfeld '82/Presets/"
