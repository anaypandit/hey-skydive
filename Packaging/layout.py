# Finder handles the app, folder and System Settings shortcut as native items.
from pathlib import Path

root = Path(defines["stage"])
app = "Hey Skydive.app"
shortcut = "Security.inetloc"
files = [str(root / app), str(root / shortcut)]
hide_extensions = [shortcut]
symlinks = {"Applications": "/Applications"}
icon = str(root / app / "Contents/Resources/Hey.icns")
background = str(root / "Install.png")
# Finder includes the title bar in this frame. Leave room for the icon labels
# even when a user keeps Finder's path bar visible.
window_rect = ((220, 90), (620, 524))
icon_size = 112
text_size = 14
icon_locations = {app: (158, 168), "Applications": (462, 168), shortcut: (507, 331)}
# Leave app extension visibility to Finder. SetFile would add com.apple.FinderInfo
# to the bundle, which fails strict signature verification on the disk image.
format = "ULMO"
compression_level = 9
