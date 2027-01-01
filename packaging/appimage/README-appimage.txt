Okhor (অক্ষর) — Bangla keyboard, AppImage edition
====================================================

Single-file portable build: terminal app + IBus engine files.
No extraction needed to run the terminal app:

    ./Okhor-x86_64.AppImage            # opens the terminal app
    ./Okhor-x86_64.AppImage --help     # terminal app flags

IMPORTANT — what an AppImage can and cannot do
---------------------------------------------
An AppImage runs sandboxed to its own files: it CANNOT register
a system-wide input method. IBus only loads keyboard engines
from system component dirs (/usr/share/ibus/component) or from
your per-user dir (~/.local/share/ibus/component). So the
AppImage does the honest per-user thing instead:

* First run notices the engine is not installed for your user
  and asks (in a terminal) whether to install it now.
* Any time, explicitly:

      ./Okhor-x86_64.AppImage --install-ibus

  copies the bundled engine to ~/.local/share/okhor/, writes
  ~/.local/share/ibus/component/okhor.xml, and restarts IBus.
  No sudo, because it is your own user dir. The engine then
  runs from that per-user copy, exactly like the tarball
  installer's ./install.sh.

REQUIREMENTS (already on most GNOME/KDE desktops)
-------------------------------------------------
* IBus              (Arch: sudo pacman -S ibus)
* python3 + python3-gi bindings
                    (Arch: sudo pacman -S python python-gobject)
* A Bengali font for Bangla glyphs (Noto Sans Bengali etc.)

After --install-ibus, add the keyboard: GNOME Settings ->
Keyboard -> Input Sources -> + -> Bangla -> Okhor Bangla
(KDE/other: your desktop's IBus settings, engine "okhor").

Prefer a system-wide install? Use the Arch package
(okhor-app-*.pkg.tar.zst) or the .deb/tarball from the release
page instead of the AppImage.

UNINSTALL
---------
    rm -rf ~/.local/share/okhor ~/.local/share/ibus/component/okhor.xml
    ibus restart
Then delete the .AppImage file itself whenever you like.

Project: https://github.com/Zul-Qarnain/okhor-app
License: MIT
