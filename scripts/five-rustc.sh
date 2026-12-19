#!/bin/sh
# Normalise Cargo's absolute-path-derived metadata for the two private crates
# generated in the 1581 build tree. Other crates retain their original names.
set -eu
case " $* " in
  *" --crate-name retro_drive1581 "*) id=retro_drive1581 ;;
  *" --crate-name retro_1581_firmware "*) id=retro_1581_firmware ;;
  *) exec "$@" ;;
esac
for arg do
    shift
    case "$arg" in
        metadata=*) arg="metadata=$id" ;;
        -Cmetadata=*) arg="-Cmetadata=$id" ;;
    esac
    set -- "$@" "$arg"
done
exec "$@" "--remap-path-prefix=${RETRO_FIVE_OUT:?}=/build"
