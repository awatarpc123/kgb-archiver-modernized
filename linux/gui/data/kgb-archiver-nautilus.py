# kgb-archiver - extension of the GNOME Files (Nautilus) context menu.
# Needs python3-nautilus (nautilus-python); without it this file is not loaded.
#
# Files and directories: "Compress to a KGB archive..."; .kgb archives: "Extract here" and "Extract to...".
import gettext
import locale
import os
import subprocess
from urllib.parse import unquote, urlparse

import gi

try:
    gi.require_version("Nautilus", "4.0")
except ValueError:
    try:
        gi.require_version("Nautilus", "3.0")
    except ValueError:
        pass
from gi.repository import GObject, Nautilus  # noqa: E402

PROGRAM = "kgb-archiver"

_PL = {
    "Compress to a KGB archive...": "Spakuj do archiwum KGB…",
    "Extract here": "Rozpakuj tutaj",
    "Extract to...": "Rozpakuj do…",
}


def _t(text):
    try:
        lang = (locale.getlocale()[0] or os.environ.get("LANG", "")).lower()
    except Exception:
        lang = ""
    if lang.startswith("pl"):
        return _PL.get(text, text)
    return text


def _local_path(f):
    if f.get_uri_scheme() != "file":
        return None
    return unquote(urlparse(f.get_uri()).path)


def _is_kgb(f):
    name = f.get_name() or ""
    return name.lower().endswith(".kgb") and not f.is_directory()


def _run(args):
    try:
        subprocess.Popen([PROGRAM] + args, start_new_session=True)
    except OSError:
        pass


class KgbArchiverExtension(GObject.GObject, Nautilus.MenuProvider):
    def _items(self, files):
        paths = [p for p in (_local_path(f) for f in files) if p]
        if not paths or len(paths) != len(files):
            return []
        items = []
        item = Nautilus.MenuItem(
            name="KgbArchiver::Compress",
            label=_t("Compress to a KGB archive..."),
            icon=PROGRAM,
        )
        item.connect("activate", lambda _m, p=paths: _run(["--compress"] + p))
        items.append(item)
        if len(files) == 1 and _is_kgb(files[0]):
            here = Nautilus.MenuItem(name="KgbArchiver::ExtractHere", label=_t("Extract here"), icon=PROGRAM)
            here.connect("activate", lambda _m, p=paths[0]: _run(["--extract-here", p]))
            to = Nautilus.MenuItem(name="KgbArchiver::ExtractTo", label=_t("Extract to..."), icon=PROGRAM)
            to.connect("activate", lambda _m, p=paths[0]: _run(["--extract-to", p]))
            items += [here, to]
        return items

    # Nautilus 4 passes only the files; older versions pass the window as well
    def get_file_items(self, *args):
        files = args[-1]
        return self._items(files)
