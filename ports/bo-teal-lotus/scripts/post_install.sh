# Sourced by the pmunity setup with GD and GAMEDIR set.
bo_install_fmod() (
    archive="$GD/fmodstudioapi20207android.tar.gz"
    [ -f "$archive" ] || {
        echo "Bo: FMOD Engine 2.02.07 para Android ausente de gamedata."
        exit 0
    }
    tmp=$(mktemp -d "$GAMEDIR/.fmod.XXXXXX") || exit 1
    trap 'rm -rf -- "$tmp"' EXIT
    tar -tzf "$archive" > "$tmp/files" || exit 1
    for library in libfmod.so libfmodstudio.so libresonanceaudio.so libphonon_fmod.so; do
        member=$(awk -v lib="$library" '$0 ~ ("/armeabi-v7a/" lib "$") {print; exit}' "$tmp/files")
        if [ -z "$member" ]; then
            case "$library" in
                libfmod.so|libfmodstudio.so) echo "Bo: biblioteca FMOD ausente: $library"; exit 1 ;;
                *) continue ;;
            esac
        fi
        tar -xOzf "$archive" -- "$member" > "$tmp/$library" || exit 1
        [ -s "$tmp/$library" ] || exit 1
    done
    for candidate in "$tmp"/*.so; do
        mv -f -- "$candidate" "$GAMEDIR/lib/" || exit 1
    done
    echo "Bo: bibliotecas FMOD 2.02.07 instaladas."
)
bo_install_fmod || echo "Bo: falha ao importar FMOD."
unset -f bo_install_fmod
