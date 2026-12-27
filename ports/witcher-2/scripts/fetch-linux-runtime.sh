#!/usr/bin/env bash
set -eu
root="$HOME/witcher2/runtime-deps"
mkdir -p "$root"/{lists/partial,archives/partial,overlay}
touch "$root/status"
keyring="$HOME/nsmbw/sysroot-trixie-arm64/usr/share/keyrings/debian-archive-keyring.gpg"
if [ ! -f "$keyring" ]; then
  curl -fsS https://ftp-master.debian.org/keys/archive-key-13.asc | gpg --batch --dearmor > "$root/trixie.gpg"
  keyring="$root/trixie.gpg"
fi
printf '%s\n' "deb [arch=arm64 signed-by=$keyring] https://deb.debian.org/debian trixie main" > "$root/sources.list"
options=(-o "Dir::Etc::sourcelist=$root/sources.list" -o 'Dir::Etc::sourceparts=-'
  -o "Dir::State::lists=$root/lists" -o "Dir::State::status=$root/status"
  -o "Dir::Cache::archives=$root/archives" -o 'APT::Architecture=arm64' -o 'Dir::Cache::pkgcache=' -o 'Dir::Cache::srcpkgcache=')
apt-get "${options[@]}" update
apt-get "${options[@]}" --download-only --no-install-recommends -y install libsdl2-2.0-0
for archive in "$root"/archives/*.deb; do
  dpkg-deb -x "$archive" "$root/overlay"
done
