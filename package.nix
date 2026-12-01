{
  stdenv,
  lib,
  makeDesktopItem,
  cmake,
  wrapQtAppsHook,
  pkg-config,
  qt6,
  onnxruntime,
  zstd,
}:

stdenv.mkDerivation rec {
  pname = "drawy";
  version = "0.1";

  src = lib.cleanSourceWith {
    src = ./.;
    filter = path: type: baseNameOf path != "build";
  };

  strictDeps = true;

  nativeBuildInputs = [
    cmake
    wrapQtAppsHook
    pkg-config
  ];

  desktopItem = makeDesktopItem {
    name = "Drawy";
    exec = "drawy";
    icon = "drawy";
    comment = meta.description;
    desktopName = "Drawy";
    genericName = "Drawy";
    categories = [ "Graphics" ];
  };

  buildInputs = [
    qt6.qtbase
    qt6.qttools
    onnxruntime
    zstd
  ];

  installPhase = ''
    runHook preInstall

    install -Dm755 drawy $out/bin/drawy

    for desktop_file in "$desktopItem/share/applications/*"; do
      install -Dm644 $desktop_file $out/share/applications/$(basename $desktop_file)
    done

    install -Dm644 ${./assets/logo-16.png} $out/share/icons/hicolor/16x16/apps/drawy.png
    install -Dm644 ${./assets/logo-32.png} $out/share/icons/hicolor/32x32/apps/drawy.png
    install -Dm644 ${./assets/logo-256.png} $out/share/icons/hicolor/256x256/apps/drawy.png
    install -Dm644 ${./assets/logo-512.png} $out/share/icons/hicolor/512x512/apps/drawy.png
    install -Dm644 ${./assets/logo.svg} $out/share/icons/hicolor/scalable/apps/drawy.svg
    install -Dm644 ${./LICENSES/MIT-OnlineHTR.txt} $out/share/licenses/drawy/MIT-OnlineHTR.txt

    runHook postInstall
  '';

  meta = with lib; {
    description = "Your handy, infinite, brainstorming tool";
    maintainers = with maintainers; [
      quarterstar
      yzhou216
    ];
    homepage = "https://github.com/Prayag2/drawy";
    license = licenses.gpl3Plus;
    platforms = platforms.linux;
  };
}
