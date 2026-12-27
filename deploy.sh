#!/bin/bash
# For development: build this checkout on a Zynthian, test it there and install it.
#   ./deploy.sh [host]          (default host: root@zynthian.local)
# Works from Linux, macOS and Git Bash on Windows. Uses ~/.ssh/zynthian_open_grand if it exists.
# See docs/zynthian-notes.md.
set -euo pipefail
HOST="${1:-root@zynthian.local}"
KEY="$HOME/.ssh/zynthian_open_grand"
SSH=(ssh -4 -o ServerAliveInterval=15)  # Windows changes its IPv6 address now and then, which cuts a long run
if [ -f "$KEY" ]; then SSH+=(-i "$KEY" -o IdentitiesOnly=yes); fi
cd "$(dirname "$0")"
# The build folder on the Zynthian is kept, so the next build is quick. Windows line endings break scripts there.
tar czf - --exclude=./build --exclude=./demo --exclude=./.git . | "${SSH[@]}" "$HOST" '
    set -e; cd /root; rm -rf open-grand-lv2.new; mkdir open-grand-lv2.new
    tar xzf - --no-same-owner -C open-grand-lv2.new
    grep -rlIZ "$(printf "\r")" open-grand-lv2.new | xargs -0 -r sed -i "s/\r$//"
    chmod +x open-grand-lv2.new/*.sh
    if [ -d open-grand-lv2/build ]; then mv open-grand-lv2/build open-grand-lv2.new/; fi
    rm -rf open-grand-lv2; mv open-grand-lv2.new open-grand-lv2'
"${SSH[@]}" "$HOST" 'cd /root/open-grand-lv2 && ./package.sh native && ./install.sh build/package-native/open-grand-lv2-arm64.tar.gz'
