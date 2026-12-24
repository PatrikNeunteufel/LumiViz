#!/bin/bash
# Prepare a Linux machine (Claude Code cloud session) for the checks of the source code: tools/lang/bindings.py needs
# a compiler, Qt and the headers of all externals. The program itself is built and tested on Windows by GitHub Actions.
#
#     bash tools/ci/cloud_setup.sh          again and again if need be, it only does what is missing
#     source ~/lumi_env/activate.sh         in every new shell
#
# Everything goes into ~/lumi_env (3 GB); no root needed. Hosts: github.com, conda.anaconda.org, pypi.org, un4seen.com.
# un4seen.com is not in the default list of a cloud environment and has to be allowed there.
set -euo pipefail
cd "$(dirname "$0")/../.."
HOME_DIR=${LUMI_ENV:-$HOME/lumi_env}
MAMBA=2.10.0-1
BUILD=out/build/linux-clang-release
mkdir -p "$HOME_DIR"

if [ ! -x "$HOME_DIR/micromamba" ]; then
    curl -fsSL --retry 4 -o "$HOME_DIR/micromamba.part" \
        "https://github.com/mamba-org/micromamba-releases/releases/download/$MAMBA/micromamba-linux-64"
    chmod +x "$HOME_DIR/micromamba.part"
    mv "$HOME_DIR/micromamba.part" "$HOME_DIR/micromamba"
fi

if [ ! -f "$HOME_DIR/env/ready" ]; then
    # The same Qt and the same major version of Clang as on Windows.
    rm -rf "$HOME_DIR/env"
    MAMBA_ROOT_PREFIX="$HOME_DIR/root" "$HOME_DIR/micromamba" create -y -q -p "$HOME_DIR/env" --override-channels -c conda-forge \
        python=3.12 cmake=4.2.3 ninja=1.13.2 clang=22.1.8 clangxx=22.1.8 libclang=22.1.8 \
        qt6-main=6.10.1 qt6-multimedia=6.10.1 libgl-devel=1.7.1 libegl-devel=1.7.1 libopengl-devel=1.7.1 xorg-libx11
    "$HOME_DIR/env/bin/python" -m pip install -q numpy==2.5.0 scipy==1.18.0 pillow==12.2.0      # as tools/ci/requirements.txt
    rm -rf "$HOME_DIR/root/pkgs"
    touch "$HOME_DIR/env/ready"
fi

cat > "$HOME_DIR/activate.sh" <<EOF
export PATH="$HOME_DIR/env/bin:$HOME_DIR/env/lib/qt6/bin:\$PATH"
export QT_ROOT="$HOME_DIR/env" CMAKE_PREFIX_PATH="$HOME_DIR/env" LIBCLANG="$HOME_DIR/env/lib/libclang.so"
export PYTHONDONTWRITEBYTECODE=1 PYTHONUTF8=1
EOF
source "$HOME_DIR/activate.sh"

python tools/ci/windows_ci.py bass
for package in bass24 bassflac24 bassmix24; do          # under Linux CMakeCraft looks for the headers there; not tracked
    ln -sfn win/c "externals/bass/$package/linux"
done
cmake --preset linux-clang-release > "$HOME_DIR/configure.txt" 2>&1 || { tail -40 "$HOME_DIR/configure.txt"; exit 1; }
python - "$BUILD/compile_commands.json" <<'EOF'
import json, sys
print(len(json.load(open(sys.argv[1]))), "sources in the build")
EOF
python tools/lang/selftest.py | tail -1
echo "ready: source $HOME_DIR/activate.sh"
