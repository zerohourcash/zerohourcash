#!/usr/bin/env bash
# Run inside the prepared Linux MinGW builder, with static Qt/OpenSSL and depends.
set -euo pipefail
root="$(pwd)"
deps="$root/depends/x86_64-w64-mingw32"
qt="$root/qt-ssl-prefix"
archive="$root/libzhp2p-windows.a"
for required in "$archive" "$root/zhcash-bootstrap.exe" "$qt/lib/libQt5Core.a"; do
  test -f "$required" || { echo "Missing build prerequisite: $required" >&2; exit 1; }
done
export PATH="$deps/native/bin:$PATH"
export PKG_CONFIG_PATH="$qt/lib/pkgconfig:$deps/lib/pkgconfig"
./autogen.sh
CC=x86_64-w64-mingw32-gcc-posix CXX=x86_64-w64-mingw32-g++-posix ./configure \
  --host=x86_64-w64-mingw32 --prefix="$deps" --with-gui=qt5 \
  --with-boost="$deps" --with-boost-libdir="$deps/lib" \
  --with-qt-incdir="$qt/include" --with-qt-libdir="$qt/lib" \
  --with-qt-bindir="$qt/bin" --with-qt-plugindir="$qt/plugins" \
  --disable-tests --disable-bench --disable-gui-tests --disable-bip70 --with-incompatible-bdb \
  CPPFLAGS="-DENABLE_EMBEDDED_ZHP2P -I$qt/include -I$deps/include" \
  LDFLAGS="-L$qt/lib -L$deps/lib" \
  LIBS="-lqtfreetype -lssl -lcrypto -lcrypt32 $archive -lwinmm -lntdll -lws2_32 -liphlpapi -luserenv -lbcrypt" \
  BDB_LIBS="-L$deps/lib -ldb_cxx-4.8" BDB_CFLAGS="-I$deps/include"
make -j"${ZHC_BUILD_JOBS:-2}"
