#!/usr/bin/env bash
set -euo pipefail
format=$1
version=$2
[[ $version =~ ^([0-9]+\.[0-9]+\.[0-9]+)-pre-alpha\.([0-9]+)$ ]]
base=${BASH_REMATCH[1]}
revision=${BASH_REMATCH[2]}
bundle=dist/quickplayer-linux-x86_64
mkdir -p build dist/release
work=$(mktemp -d "$PWD/build/package.XXXXXX")
trap 'rm -rf "$work"' EXIT
root=$work/root
out=$PWD/dist/release/quickplayer-$version-linux-x86_64
export SDL_VIDEODRIVER=dummy
stage() {
    local prefix=$1 id=$2
    mkdir -p "$prefix"/{bin,lib/quickplayer}
    cp -a "$bundle/." "$prefix/lib/quickplayer/"
    ln -s ../lib/quickplayer/quickplayer "$prefix/bin/quickplayer"
    install -Dm644 assets/icons/quickplayer.svg "$prefix/share/icons/hicolor/scalable/apps/$id.svg"
    install -Dm644 packaging/quickplayer.png "$prefix/share/icons/hicolor/512x512/apps/$id.png"
    install -Dm644 packaging/quickplayer.desktop "$prefix/share/applications/$id.desktop"
    sed -i "s/^Icon=.*/Icon=$id/" "$prefix/share/applications/$id.desktop"
    "$prefix/bin/quickplayer" --self-test
}
case $format in
tar)
    tar -C dist -czf "$out.tar.gz" quickplayer-linux-x86_64
    tar -xzf "$out.tar.gz" -C "$work"
    "$work/quickplayer-linux-x86_64/quickplayer" --self-test ;;
deb)
    stage "$root/usr" quickplayer
    mkdir "$root/DEBIAN"
    cat > "$root/DEBIAN/control" <<END
Package: quickplayer
Version: $base~prealpha$revision-1
Architecture: amd64
Section: video
Priority: optional
Maintainer: parallelminds <259219088+parallel-minds0@users.noreply.github.com>
Depends: libc6 (>= 2.39), libsdl2-2.0-0, libmpv2 (>= 0.38)
Description: Video player and timeline editor with a live Scheme console
END
    dpkg-deb --root-owner-group --build "$root" "$out.deb"
    dpkg-deb -x "$out.deb" "$work/check"
    "$work/check/usr/bin/quickplayer" --self-test ;;
rpm)
    stage "$root/usr" quickplayer
    cat > "$work/quickplayer.spec" <<END
Name: quickplayer
Version: $base~prealpha$revision
Release: 1%{?dist}
Summary: Video player and timeline editor with a live Scheme console
License: GPL-3.0-only
Requires: mpv-libs >= 0.38
%description
quickplayer provides video playback and multi-track editing.
%install
mkdir -p %{buildroot}
cp -a "$root/." %{buildroot}/
%files
/usr/bin/quickplayer
/usr/lib/quickplayer
/usr/share/applications/quickplayer.desktop
/usr/share/icons/hicolor/scalable/apps/quickplayer.svg
/usr/share/icons/hicolor/512x512/apps/quickplayer.png
END
    rpmbuild --define "_tmppath $work" --define "_topdir $work/rpm" -bb "$work/quickplayer.spec"
    cp "$work"/rpm/RPMS/x86_64/quickplayer-[0-9]*.rpm "$out.rpm"
    rpm -qpR "$out.rpm" ;;
portable)
    # linuxdeploy puts the actual executables in usr/bin. Keep their data beside them.
    app=$work/AppDir
    mkdir -p "$app/usr/bin"
    cp -a "$bundle/." "$app/usr/bin/"
    export APPIMAGE_EXTRACT_AND_RUN=1 OUTPUT="$out.AppImage"
    build/linuxdeploy --appdir "$app" -d packaging/quickplayer.desktop \
        -i packaging/quickplayer.png --output appimage
    test -s "$app/quickplayer.png"
    desktop-file-validate "$app/quickplayer.desktop"
    "$OUTPUT" --self-test
    export XDG_DATA_HOME="$work/registration"
    "$OUTPUT" --register
    desktop-file-validate "$XDG_DATA_HOME/applications/quickplayer-portable.desktop"
    "$OUTPUT" --unregister
    test ! -e "$XDG_DATA_HOME/applications/quickplayer-portable.desktop"
    unset XDG_DATA_HOME
    id=io.github.parallel_minds0.quickplayer
    fp=$work/flatpak
    flatpak build-init "$fp" "$id" org.freedesktop.Platform org.freedesktop.Platform 25.08
    cp -a "$app/usr/." "$fp/files/"
    cd "$fp/files/share"
    mv applications/{quickplayer,$id}.desktop
    sed -i "s/^Icon=.*/Icon=$id/" "applications/$id.desktop"
    mv icons/hicolor/512x512/apps/{quickplayer,$id}.png
    install -Dm644 "$OLDPWD/assets/icons/quickplayer.svg" "icons/hicolor/scalable/apps/$id.svg"
    cd - >/dev/null
    flatpak build-finish --command=quickplayer --socket=wayland --socket=fallback-x11 \
        --socket=pulseaudio --share=ipc --device=dri --filesystem=host:ro "$fp"
    flatpak build-export "$work/repo" "$fp" stable
    flatpak build-bundle --runtime-repo=https://flathub.org/repo/flathub.flatpakrepo \
        "$work/repo" "$out.flatpak" "$id" stable
    flatpak install --user -y --noninteractive --bundle "$out.flatpak"
    flatpak run --env=SDL_VIDEODRIVER=dummy "$id" --self-test ;;
*) exit 2 ;;
esac
