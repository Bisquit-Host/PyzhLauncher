#!/bin/zsh
# package-macos.sh <build folder> <Qt folder> <output folder>
#
# Signed with the certificate in $SIGN_ID. Without one, the app only gets an "ad hoc" signature, and has to be allowed in the system settings.
set -e
BUILD=${1:?} QT=${2:?} OUT=${3:?}; ROOT=${0:A:h}/..; APP="$OUT/Pyzh Launcher.app"
[ -e "$APP" ] && { echo "$APP exists already"; exit 1; }
mkdir -p $OUT
# The bundle is signed below. CMake tries that as well, but can't because of the jar files.
(cmake --install $BUILD --prefix ${OUT:A} && cmake --install $BUILD --prefix ${OUT:A} --component bundle) > $OUT/install.log 2>&1 || true
mv $OUT/PrismLauncher.app $APP
cp $QT/plugins/imageformats/libqsvg.dylib $APP/Contents/PlugIns/imageformats/
for f in MacOS/prismlauncher MacOS/jars/NewLaunch.jar Resources/Assets.car Resources/qt.conf PlugIns/platforms/libqcocoa.dylib PlugIns/tls Frameworks/QtWidgets.framework Frameworks/QtSvg.framework; do
    [ -e "$APP/Contents/$f" ] || { echo "$f is missing, see $OUT/install.log"; exit 1; }
done
if [ -n "$SIGN_ID" ]; then
    SIGN=(codesign --force --timestamp --options runtime --sign $SIGN_ID); ENTITLEMENTS=$ROOT/program_info/App.entitlements
else
    SIGN=(codesign --force --options runtime --sign -); ENTITLEMENTS=$ROOT/program_info/AdhocSignedApp.entitlements
fi
xattr -cr $APP
$SIGN $APP/Contents/PlugIns/**/*.dylib(.) $APP/Contents/Frameworks/*.framework $APP/Contents/MacOS/jars/*.jar
$SIGN --entitlements $ENTITLEMENTS $APP
codesign --verify --deep --strict $APP && rm $OUT/install.log && echo "$APP"
