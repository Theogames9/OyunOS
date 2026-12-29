#!/usr/bin/env bash
# Runs the real installer on a throwaway test machine that has no GPU, then
# installs one small game through the library, as a player would.
set -euxo pipefail
sudo loginctl enable-linger "$USER"
XDG_RUNTIME_DIR=/run/user/$(id -u)
export XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS=unix:path=$XDG_RUNTIME_DIR/bus
for _ in {1..20}; do [[ -S $XDG_RUNTIME_DIR/bus ]] && break; sleep 1; done

OYUN_REPO="file://$PWD" bash install.sh
systemctl --user is-active oyun-optimizer-sync.timer
systemctl --user start oyun-optimizer-sync.service
~/.local/bin/oyun-optimizer run -- true

~/.local/share/oyun-kitabxana/app/oyun-kitabxana --no-window >url.txt &
trap 'kill %1' EXIT
for _ in {1..30}; do [[ -s url.txt ]] && break; sleep 1; done
python3 - "$(cat url.txt)" <<'PY'
import json, sys, time, urllib.request
base, token = sys.argv[1].split("/#")
GAME = "flathub:net.sourceforge.ExtremeTuxRacer"

def ask(path, data=None):
    req = urllib.request.Request(base + path, data and json.dumps(data).encode(),
                                 {"X-Token": token})
    return json.load(urllib.request.urlopen(req, timeout=30))

assert ask("/api/games")["light"], "a machine without a GPU must be light"
ask("/api/action", {"id": GAME, "action": "install"})
seen, end = set(), time.time() + 600
while time.time() < end:
    game = next(g for g in ask("/api/games")["games"] if g["id"] == GAME)
    status = game["status"]
    seen.add((status["state"], status.get("pct")))
    if status["state"] == "installed" or status.get("error"):
        break
    time.sleep(0.5)
print(sorted(seen, key=str), status)
assert status["state"] == "installed", status
assert any(pct for _, pct in seen), "no progress was shown"
PY

# --- the upscaler for cards without Vulkan
gl=~/.local/share/oyun-optimizer/gl
sudo apt-get install -yq xvfb >/dev/null
gcc -O2 tests/glscale_test.c -o gltest -lGL -lX11 -ldl -lm
xvfb-run -a -s "-screen 0 1280x720x24" bash -euxc "
    ./gltest scale 5
    LD_PRELOAD=$gl/glscale64.so OYUN_GL_WINDOW=1 OYUN_GL_STATE=\$PWD/gl.txt ./gltest scale 25
    cat gl.txt
    LD_PRELOAD=$gl/glscale64.so OYUN_GL_WINDOW=1 OYUN_GL_STATE=\$PWD/gl2.txt ./gltest coord 6
    cat gl2.txt
"
read -r step _ _ _ bad <gl.txt
[[ $step -gt 0 && $bad -eq 0 ]]
read -r _ _ _ _ bad <gl2.txt
[[ $bad -eq 1 ]]

# A real game from the library, scaled inside its sandbox.
(timeout 60 xvfb-run -a -s "-screen 0 1280x720x24" env \
    OYUN_ID=tux OYUN_NAME=Tux ~/.local/bin/oyun-optimizer run -- \
    flatpak run --nosocket=wayland --socket=x11 \
    net.sourceforge.ExtremeTuxRacer || true) 2>&1 | tail -20
cat "$gl/tux.txt" ~/.local/share/oyun-optimizer/profiles/tux.json

# A Direct3D 9 Windows game through Wine: its frame rate must be measured.
sudo apt-get install -yq gcc-mingw-w64-i686 >/dev/null
i686-w64-mingw32-gcc -O2 tests/d3d9_test.c -o d3dgame.exe -ld3d9 -mwindows
timeout 240 xvfb-run -a -s "-screen 0 1280x720x24" \
    ~/.local/bin/oyun-optimizer exe d3dgame.exe 2>&1 | tail -20
cat ~/.local/share/oyun-optimizer/profiles/d3dgame-*.json
grep -q '"fps"' ~/.local/share/oyun-optimizer/profiles/d3dgame-*.json
