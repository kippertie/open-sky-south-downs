#!/bin/bash
# Offline restore for the Great Britain edition. Launches neither app.
set -euo pipefail
export PATH=/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C
unset CDPATH
cd -P -- "$(/usr/bin/dirname "$0")"
folder=$(/bin/pwd -P)
parent=$(/usr/bin/dirname "$folder")
base="$parent/Open Sky Atlas.app"
output="$parent/Open Sky Atlas 280713.app"
stage=''
publish_lock=''

stop_install() { printf '\n%s\n' "$1" >&2; exit 1; }
retain_incomplete() {
    if [[ -n "$publish_lock" ]]; then
        /bin/rmdir "$publish_lock" || true
    fi
    if [[ -n "$stage" && -d "$stage" ]]; then
        printf '\nYour existing app is unchanged. The incomplete copy is at\n%s\n' "$stage" >&2
    fi
}
trap retain_incomplete EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

check_destination() {
    if [[ -e "$output" || -L "$output" ]]; then
        stop_install 'An item named Open Sky Atlas 280713.app is already present. It will be kept.'
    fi
}
verify_atlas() {
    local path="$1" code="$2" label="$3"
    /usr/bin/codesign --display --verbose=4 "$path" 2>&1 |
        /usr/bin/grep -Fx "CDHash=$code" >/dev/null ||
        stop_install "This is a different edition of $label."
    /usr/bin/codesign --verify --deep --strict "$path" ||
        stop_install "$label could not be verified. Use a fresh, complete copy."
}

printf '%s\n' 'Open Sky Atlas · Touring motor glider update for Mac' 'Creates a new 280713 copy from your complete 280709 installation.'
check_destination
[[ -d "$base" && ! -L "$base" ]] ||
    stop_install 'Keep the extracted folder beside the actual 280709 Open Sky Atlas.app and try again.'
[[ -w "$parent" ]] || stop_install 'Choose a folder that you can write to.'
[[ -d Files && ! -L Files ]] || stop_install 'The Files folder is missing. Extract the ZIP again.'
odd=$(/usr/bin/find Files ! -type f ! -type d -print -quit)
[[ -z "$odd" ]] || stop_install 'Unexpected item inside the update. Extract the ZIP again.'
count=$(/usr/bin/find Files -type f -print | /usr/bin/wc -l)
[[ "$count" -eq @COUNT@ ]] || stop_install 'The set of update files has changed. Extract the ZIP again.'
printf '%s\n' 'Checking the touring update files…'
/usr/bin/shasum -a 256 -c - >/dev/null <<'SUMS' || stop_install 'The new files could not be verified. Extract the ZIP again.'
@SUMS@
SUMS

read -r device available < <(/bin/df -kP "$parent" | /usr/bin/awk 'END{print $1, $4}')
base_device=$(/bin/df -kP "$base" | /usr/bin/awk 'END{print $1}')
if [[ "$device" != "$base_device" ]] ||
   ! /sbin/mount -t apfs | /usr/bin/awk -v dev="$device" '$1==dev {yes=1} END{exit !yes}'; then
    [[ "$available" -gt 240000000 ]] || stop_install 'Use the same APFS drive as the original app or leave room for a complete 237 GB copy.'
fi
[[ "$available" -gt 2500000 ]] || stop_install 'Allow at least 3 GB of working space on the APFS drive.'
links=$(/usr/bin/find "$base" ! -type d ! -type f -print -quit)
[[ -z "$links" ]] || stop_install 'The original app contains a link or special file. Use a complete installation.'
printf '%s\n' 'Checking the original app. This can take many minutes on a large SSD.'
verify_atlas "$base" '@BASE@' 'Open Sky Atlas 280709'

printf '%s\n' 'Making an independent copy. APFS can share the unchanged scenery.'
stage=$(/usr/bin/mktemp -d "$parent/Atlas unfinished.XXXXXXXX")
/bin/cp -cpR "$base/." "$stage" || stop_install 'Copy failed. Check free space and write access.'
[[ ! "$stage/Contents/MacOS/SouthDowns" -ef "$base/Contents/MacOS/SouthDowns" ]] ||
    stop_install 'The copy is not independent. Stopping before applying the new files.'
/bin/cp -cpR Files/. "$stage" || stop_install 'The touring update could not be copied.'
/bin/chmod 755 "$stage" "$stage/Contents/MacOS/SouthDowns"
printf '%s\n' 'Checking the new app and its scenery…'
verify_atlas "$stage" '@TARGET@' 'Open Sky Atlas 280713'

lock="$parent/.Atlas 280713 placing"
/bin/mkdir "$lock" || stop_install 'Another installation is finishing in this folder.'
publish_lock="$lock"
check_destination
/bin/mv -nh "$stage" "$output"
[[ ! -e "$stage" && -d "$output" ]] || stop_install 'Could not place the new app.'
stage=''
printf '\n%s\n%s\n' 'Open this app in Finder when you want to fly.' "$output"
