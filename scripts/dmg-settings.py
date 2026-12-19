"""Finder layout used by the macOS build job only."""
from pathlib import Path

format = 'UDZO'
files = [defines['app']]
symlinks = {'Applications': '/Applications'}
icon_locations = {'CVMStudio.app': (152, 214), 'Applications': (488, 214)}
background = str(Path('scripts/dmg.png').resolve())
icon = str(Path('themes/studio.icns').resolve())
window_rect = ((120, 120), (640, 380))
default_view = 'icon-view'
icon_size = 100
text_size = 13
show_toolbar = False
show_status_bar = False
show_pathbar = False
