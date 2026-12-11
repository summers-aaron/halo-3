#!/usr/bin/env bash
# Per-user Halo 3 AppImage installer. Also bundled with the graphical launcher.
set -euo pipefail

usage() {
    echo "Usage: install-linux.sh [--prerelease | --version TAG | --from-file PATH | --uninstall]"
}

die() { echo "Halo 3: $*" >&2; exit 1; }

# Keep the release installer usable as a single file, including offline.
write_icon() {
    cat <<'SVG'
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256">
  <defs>
    <radialGradient id="bg" cx="50%" cy="45%" r="60%">
      <stop offset="0%" stop-color="#1e2d3d"/>
      <stop offset="100%" stop-color="#090e14"/>
    </radialGradient>
    <linearGradient id="ring" x1="10%" y1="10%" x2="90%" y2="90%">
      <stop offset="0%" stop-color="#94dcff"/>
      <stop offset="35%" stop-color="#2e8fd6"/>
      <stop offset="56%" stop-color="#284664"/>
      <stop offset="78%" stop-color="#e58316"/>
      <stop offset="100%" stop-color="#ffd166"/>
    </linearGradient>
  </defs>
  <rect width="256" height="256" rx="48" fill="url(#bg)"/>
  <circle cx="128" cy="128" r="92" fill="none" stroke="url(#ring)" stroke-width="18"/>
  <circle cx="128" cy="128" r="74" fill="none" stroke="#c8ecff" stroke-width="2.5" opacity="0.5"/>
  <text x="128" y="153" text-anchor="middle" font-family="sans-serif" font-weight="700" font-size="76" fill="#e6f5ff" letter-spacing="2">H3</text>
</svg>
SVG
}

# Encode a desktop-entry string. Exec arguments need an additional quoting layer.
desktop_string() {
    local s=${1//\\/\\\\}
    s=${s//$'\t'/\\t}
    s=${s//$'\r'/\\r}
    printf '%s' "${s//$'\n'/\\n}"
}

exec_argument() {
    local s=${1//\\/\\\\}
    s=${s//\"/\\\"}
    s=${s//\$/\\\$}
    s=${s//\`/\\\`}
    printf '"%s"' "$(desktop_string "${s//%/%%}")"
}

write_desktop() {
    local cmd
    # A desktop entry's executable name cannot contain '='. Pass the path as an argument.
    cmd="/bin/bash -- $(exec_argument "$wrapper")"
    cat <<EOF
[Desktop Entry]
Type=Application
Name=Halo 3
Comment=Native 64-bit PC Port of Halo 3 (Xbox 360)
Exec=$cmd %f
TryExec=$(desktop_string "$image")
Icon=halo3
Categories=Game;ActionGame;
Terminal=false
StartupWMClass=halo3
MimeType=application/x-cd-image;
Actions=Setup;
X-Halo3-Installer=true

[Desktop Action Setup]
Name=Setup & Maintenance
Exec=$cmd --setup
EOF
}

write_wrapper() {
    printf '#!/usr/bin/env bash\n# Installed by Halo 3\n%s\n' "$image_assignment"
    cat <<'EOF'
# The version probe exercises the actual mount without starting setup or the game.
if [[ -z ${APPIMAGE_EXTRACT_AND_RUN:-} ]] &&
   { [[ ! -r /dev/fuse || ! -w /dev/fuse ]] || ! "$image" --version >/dev/null 2>&1; }; then
    export APPIMAGE_EXTRACT_AND_RUN=1
fi
exec "$image" "$@"
EOF
}

owns_desktop() {
    [[ -f $desktop && ! -L $desktop ]] && grep -Fxq 'X-Halo3-Installer=true' "$desktop"
}

owns_wrapper() {
    [[ -f $wrapper && ! -L $wrapper ]] && grep -Fxq '# Installed by Halo 3' "$wrapper" &&
        grep -Fxq -- "$image_assignment" "$wrapper"
}

refresh_menu() {
    if [[ -d $apps ]] && command -v update-desktop-database >/dev/null; then
        update-desktop-database "$apps" || true
    fi
    if [[ -d $theme ]] && command -v gtk-update-icon-cache >/dev/null; then
        gtk-update-icon-cache -q -t -f "$theme" || true
    fi
}

verify_checksum() {
    local checksum=$1 name=$2 expected actual
    expected=$(awk -v name="$name" -v sums="$3" '
        { sub(/\r$/, ""); file=$0; sub(/^[[:xdigit:]]+ [ *]/, "", file) }
        file == name || (sums == name ".sha256" && NF == 1) { print $1 }
    ' "$checksum")
    [[ $expected =~ ^[[:xdigit:]]{64}$ ]] || die "Missing or invalid SHA-256 for $name."
    actual=$(sha256sum < "$new_image")
    [[ ${actual%% *} == "${expected,,}" ]] || die "SHA-256 mismatch for $name. Install cancelled."
    echo "Verified SHA-256 for $name."
}

fetch_release() {
    local tag=$1 include_pre=${2:-0} releases=https://github.com/summers-aaron/halo-3/releases
    local curl=(curl -q -sSL --retry 2 --connect-timeout 10 --globoff --proto '=https' --proto-redir '=https')
    local latest name=Halo3-x86_64.AppImage base sums status
    if [[ -z $tag ]]; then
        if [[ $include_pre == 1 ]]; then
            local api_url="${HALO3_UPDATE_API_BASE:-https://api.github.com/repos/summers-aaron/halo-3}/releases?per_page=20"
            local json
            json=$("${curl[@]}" --max-filesize 2097152 -H 'User-Agent: halo3-pc-updater' \
                -H 'Accept: application/vnd.github+json' "$api_url") \
                || die "Could not fetch Halo 3 releases."
            tag=$(python3 -c '
import json, sys
for rel in json.load(sys.stdin):
    if not isinstance(rel, dict) or rel.get("draft"):
        continue
    names = {a.get("name", "") for a in rel.get("assets", [])}
    if "Halo3-x86_64.AppImage" in names:
        print(rel.get("tag_name", ""))
        break
' <<< "$json")
            [[ -n $tag ]] || die "Could not find a Halo 3 release or pre-release."
        else
            latest=$("${curl[@]}" -fI -o /dev/null -w '%{url_effective}' "$releases/latest")
            [[ $latest == "$releases/tag/"* ]] || die "Could not find the latest Halo 3 release."
            tag=${latest#"$releases/tag/"}
        fi
    fi
    base="$releases/download/$tag"
    echo "Downloading $name ($tag)..."
    "${curl[@]}" -f -o "$new_image" "$base/$name"
    for sums in "$name.sha256" SHA256SUMS SHA256SUMS.txt checksums.txt; do
        status=$("${curl[@]}" --max-filesize 1048576 -o "$sum_file" -w '%{http_code}' "$base/$sums")
        case $status in
            200) verify_checksum "$sum_file" "$name" "$sums"; return ;;
            404) continue ;;
            *) die "Could not read $sums (HTTP $status). Install cancelled." ;;
        esac
    done
    echo "This release has no SHA-256 checksum." >&2
}

install_image() {
    local source=$1 tag=$2 include_pre=${3:-0} dest existing_install=false
    if [[ -n $source ]]; then
        [[ -f $source && -s $source && -r $source ]] || die "Cannot read AppImage at $source."
    fi
    for dest in "$image" "$desktop" "$icon" "$wrapper"; do
        [[ ! -L $dest && ( ! -e $dest || -f $dest ) ]] || die "Unexpected file at $dest."
    done
    [[ ! -e $desktop ]] || owns_desktop || die "An existing desktop entry uses $desktop."
    [[ ! -e $wrapper ]] || owns_wrapper || die "An existing command uses $wrapper."
    if owns_desktop || owns_wrapper; then
        existing_install=true
    else
        [[ ! -e $icon ]] || write_icon | cmp -s - "$icon" || die "An existing icon uses $icon."
    fi

    local update_desktop=true
    if [[ $existing_install == true ]] && ! owns_desktop; then
        update_desktop=false
    fi

    mkdir -p -- "${image%/*}" "${wrapper%/*}" "${icon%/*}"
    if [[ $update_desktop == true ]]; then
        mkdir -p -- "$apps"
    fi
    # Stage on each destination filesystem so updates never truncate a running copy.
    new_image=$(mktemp -- "${image%/*}/.Halo3.AppImage.XXXXXXXX")
    sum_file=$(mktemp -- "${image%/*}/.checksum.XXXXXXXX")
    new_wrapper=$(mktemp -- "${wrapper%/*}/.halo3.XXXXXXXX")
    new_icon=$(mktemp -- "${icon%/*}/.halo3.XXXXXXXX")
    if [[ $update_desktop == true ]]; then
        new_desktop=$(mktemp -- "$apps/.halo3.XXXXXXXX")
    fi

    if [[ -n $source ]]; then
        cp -- "$source" "$new_image"
        if [[ -f $source.sha256 ]]; then
            verify_checksum "$source.sha256" "${source##*/}" "${source##*/}.sha256"
        fi
    else
        fetch_release "$tag" "$include_pre"
    fi
    [[ -s $new_image ]] || die "The AppImage is empty."
    if [[ $existing_install == false && -e $image ]]; then
        cmp -s -- "$new_image" "$image" || die "An existing file uses $image."
    fi

    write_wrapper > "$new_wrapper"
    write_icon > "$new_icon"
    chmod 755 "$new_image" "$new_wrapper"
    chmod 644 "$new_icon"
    mv -fT -- "$new_wrapper" "$wrapper"
    mv -fT -- "$new_image" "$image"
    mv -fT -- "$new_icon" "$icon"
    if [[ $update_desktop == true ]]; then
        write_desktop > "$new_desktop"
        chmod 644 "$new_desktop"
        mv -fT -- "$new_desktop" "$desktop"
    fi
    refresh_menu
    echo "Installed Halo 3. Open it from Applications or run $wrapper."
}

uninstall() {
    if owns_wrapper || owns_desktop; then
        rm -f -- "$image" "$icon"
        if owns_desktop; then rm -f -- "$desktop"; fi
        if owns_wrapper; then rm -f -- "$wrapper"; fi
        refresh_menu
    fi
    echo "Halo 3 is removed from Applications. Your game data is preserved."
}

main() {
    local source='' tag='' mode=install include_pre=0
    case "${1:-}" in
        -h|--help) usage; return ;;
        --uninstall|--status) mode=${1#--}; shift ;;
        --prerelease) include_pre=1; shift ;;
        --version|--from-file)
            [[ $# -eq 2 && -n $2 ]] || { usage >&2; exit 2; }
            if [[ $1 == --version ]]; then tag=$2; else source=$2; fi
            shift 2 ;;
    esac
    [[ $# -eq 0 ]] || { usage >&2; exit 2; }
    if [[ -e /.flatpak-info || -n ${FLATPAK_ID:-} || ${RECOMPLAUNCHER:-} == 1 || -n ${RECOMPLAUNCHER_DATA:-} ]]; then
        return 0
    fi

    [[ ${HOME:-} == /* ]] || die "HOME must be an absolute path."
    local data=${XDG_DATA_HOME:-$HOME/.local/share}
    [[ $data == /* ]] || data=$HOME/.local/share
    local image=$data/halo3/Halo3.AppImage wrapper=$HOME/.local/bin/halo3
    local apps=$data/applications theme=$data/icons/hicolor
    local desktop=$apps/halo3.desktop icon=$theme/scalable/apps/halo3.svg image_assignment
    LC_ALL=C printf -v image_assignment 'image=%q' "$image"
    if [[ $mode == status ]]; then
        owns_wrapper && owns_desktop && [[ -x $image && -x $wrapper && -f $icon ]]
        return
    fi

    # Serialize menu changes without creating a persistent lock file.
    exec 9<"$HOME"
    flock -x 9
    if [[ $mode == uninstall ]]; then
        uninstall
    else
        new_image= sum_file= new_icon= new_wrapper= new_desktop=
        trap 'rm -f -- "$new_image" "$sum_file" "$new_icon" "$new_wrapper" "$new_desktop"' EXIT
        trap 'exit 1' HUP INT TERM
        install_image "$source" "$tag" "$include_pre"
    fi
}

main "$@"
