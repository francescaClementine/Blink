# Maintainer: francescaClementine <226865032+francescaClementine@users.noreply.github.com>

pkgname=blink
pkgver=0.1.1
pkgrel=1
pkgdesc='Lightweight 20-20-20 eye break reminder for X11/XFCE'
arch=('x86_64')
url='https://github.com/francescaClementine/Blink'
license=('MIT')
depends=(
  'glib2'
  'gtk3'
  'libayatana-appindicator'
  'libcanberra'
  'libx11'
  'libxss'
)
makedepends=(
  'meson'
  'ninja'
  'pkgconf'
)
source=()

build() {
  local src_dir="$startdir"
  meson setup "$srcdir/build" "$src_dir" \
    --prefix=/usr \
    --buildtype=release
  meson compile -C "$srcdir/build"
}

check() {
  meson test -C "$srcdir/build" --print-errorlogs
}

package() {
  meson install -C "$srcdir/build" --destdir "$pkgdir"
  install -Dm644 "$startdir/LICENSE" \
    "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
