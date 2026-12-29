#!/usr/bin/env bash
# Installs the game library and optimizer for the current user on
# Bazzite, Linux Mint or Ubuntu.
# Run again to update.
set -euo pipefail

# Cards without Vulkan: our OpenGL upscaler, and Wine for Windows games.
old_card() {
    command -v apt-get >/dev/null || return 0
    echo "Köhnə kart üçün alət qurulur"
    sudo dpkg --add-architecture i386
    sudo apt-get update -q
    sudo apt-get install -y gcc gcc-multilib libc6-dev libgl-dev libx11-dev \
        wine wine64 wine32:i386
    # 32-bit Windows games need the 32-bit half of the NVIDIA driver.
    if dpkg -s nvidia-driver-390 >/dev/null 2>&1; then
        sudo apt-get install -y libnvidia-gl-390:i386
    fi
    mkdir -p "$2"
    gcc -m64 -O2 -Wall -shared -fPIC -fvisibility=hidden \
        "$1/glscale.c" -o "$2/glscale64.so" -ldl -lm
    gcc -m32 -O2 -Wall -shared -fPIC -fvisibility=hidden \
        "$1/glscale.c" -o "$2/glscale32.so" -ldl -lm
}

main() {
    local repo=${OYUN_REPO:-https://raw.githubusercontent.com/Theogames9/OyunOS/main}
    local app=$HOME/.local/share/oyun-kitabxana/app
    local opt=$HOME/.local/share/oyun-optimizer
    local menu=$HOME/.local/share/applications
    local units=$HOME/.config/systemd/user

    if [[ $EUID -eq 0 ]]; then
        echo "Bunu sudo olmadan işə sal." >&2
        exit 1
    fi
    if command -v apt-get >/dev/null; then # Linux Mint, Ubuntu
        echo "Lazımi paketlər qurulur, parolunu soruşa bilər"
        sudo apt-get update -q
        sudo apt-get install -y flatpak python3 curl aria2 vulkan-tools \
            x11-xserver-utils xdg-utils xdg-user-dirs libglib2.0-bin
    fi
    for tool in flatpak python3 curl; do
        command -v "$tool" >/dev/null || {
            echo "$tool tapılmadı. Bazzite, Linux Mint və Ubuntu dəstəklənir." >&2
            exit 1
        }
    done

    echo "1/4 Fayllar yüklənir"
    local tmp
    tmp=$(mktemp -d)
    # shellcheck disable=SC2064
    trap "rm -rf '$tmp'" EXIT
    for file in kitabxana/oyun-kitabxana kitabxana/index.html \
        kitabxana/catalog.json system_files/usr/bin/oyun-optimizer \
        glscale/glscale.c glscale/tune.h; do
        curl -fsSL --retry 3 "$repo/$file" -o "$tmp/$(basename "$file")"
    done
    mkdir -p "$app" "$opt" "$menu" "$units" "$HOME/.local/bin"
    install -m 755 "$tmp/oyun-kitabxana" "$app/"
    install -m 644 "$tmp/index.html" "$tmp/catalog.json" "$app/"
    install -m 755 "$tmp/oyun-optimizer" "$opt/"
    ln -sf "$opt/oyun-optimizer" "$HOME/.local/bin/oyun-optimizer"

    echo "2/4 Epic/GOG və ekran proqramları qurulur"
    flatpak remote-add --user --if-not-exists flathub \
        https://dl.flathub.org/repo/flathub.flatpakrepo
    local light=0 apps=()
    if ! command -v firefox >/dev/null || [[ -e /snap/bin/firefox ]]; then
        apps+=(org.mozilla.firefox)
    fi
    if "$opt/oyun-optimizer" vulkan; then
        apps+=(com.heroicgameslauncher.hgl)
    else
        light=1
        old_card "$tmp" "$opt/gl"
        echo "DİQQƏT: videokart Vulkan 1.3 dəstəkləmir. Yüngül oyunlar"
        echo "göstəriləcək, OpenGL upscale aləti işləyəcək, kadr generasiyası yox."
    fi
    for id in "${apps[@]}"; do
        flatpak info "$id" >/dev/null 2>&1 ||
            flatpak install --user --noninteractive flathub "$id"
    done
    if [[ $light -eq 0 ]]; then
        flatpak override --user com.heroicgameslauncher.hgl \
            --filesystem=xdg-data/oyun-optimizer:create
    fi

    echo "3/4 Arxa fon yükləyicisi qurulur"
    local brew=/home/linuxbrew/.linuxbrew/bin/brew
    if ! command -v aria2c >/dev/null && [[ ! -x ${brew%/*}/aria2c ]]; then
        if [[ -x $brew ]]; then
            "$brew" install aria2
        else
            echo "Homebrew yoxdur: torrentli oyunlar yüklənməyəcək, qalanları işləyir."
        fi
    fi

    echo "4/4 Menyu və avtomatik optimizasiya"
    cat >"$menu/oyun-kitabxana.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Oyun Kitabxanası
Exec="$app/oyun-kitabxana"
Icon=applications-games
Categories=Game;
EOF
    if command -v umu-run >/dev/null || command -v wine >/dev/null; then
        cat >"$menu/oyunos-exe.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Windows proqramını aç
Exec="$opt/oyun-optimizer" exe %f
Icon=application-x-ms-dos-executable
MimeType=application/x-ms-dos-executable;application/x-msdownload;application/vnd.microsoft.portable-executable;application/x-msi;
NoDisplay=true
EOF
    xdg-mime default oyunos-exe.desktop application/x-ms-dos-executable \
        application/x-msdownload application/vnd.microsoft.portable-executable \
        application/x-msi || true
    fi
    local desktop
    desktop=$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")
    mkdir -p "$desktop"
    install -m 755 "$menu/oyun-kitabxana.desktop" "$desktop/"

    cat >"$units/oyun-optimizer-sync.service" <<EOF
[Unit]
Description=Attach the optimizer to newly installed games

[Service]
Type=oneshot
ExecStart="$opt/oyun-optimizer" sync
EOF
    cat >"$units/oyun-optimizer-sync.timer" <<EOF
[Unit]
Description=Look for newly installed games

[Timer]
OnStartupSec=5s
OnUnitActiveSec=5min

[Install]
WantedBy=timers.target
EOF
    systemctl --user daemon-reload
    systemctl --user enable --now oyun-optimizer-sync.timer
    echo
    echo "Hazırdır. Masaüstündə \"Oyun Kitabxanası\" aç."
    [[ $light -eq 1 ]] ||
        echo "Kadr generasiyası üçün: Steam-dən Lossless Scaling al, sonra: ujust get-lsfg install"
}

main "$@"
