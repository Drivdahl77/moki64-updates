.section .rodata
.global mokie_logo_start
.global mokie_logo_end
mokie_logo_start:
.incbin "assets/branding/mokie-splash.rgb565"
mokie_logo_end:

.global mokie_desktop_logo
mokie_desktop_logo:
.incbin "assets/branding/mokie-desktop.rgb"

.global mokie_menu_icon
mokie_menu_icon:
.incbin "assets/branding/moki-menu.rgba"

# TUEY 64 rich-text fonts (scripts/make_tuey_fonts.py, read by tuey::Fonts).
.global tuey_fonts_blob
tuey_fonts_blob:
.incbin "assets/fonts/tuey-fonts.bin"
.global tuey_fonts_blob_end
tuey_fonts_blob_end:

# The English word list for Wordsmith's spell check (scripts/make_dict.py, include/spell.hpp).
.global english_dict
english_dict:
.incbin "assets/dict/english.bin"
.global english_dict_end
english_dict_end:

# TUEY 64 icons, 48x48 and 16x16 RGBA (scripts/make_tuey_icon.py).
.global tuey_icon_48
tuey_icon_48:
.incbin "assets/branding/tuey-icon-48.rgba"
.global tuey_icon_16
tuey_icon_16:
.incbin "assets/branding/tuey-icon-16.rgba"
# Bookkeeper icons, 48x48 and 16x16 RGBA (scripts/make_book_icon.py).
.global book_icon_48
book_icon_48:
.incbin "assets/branding/book-icon-48.rgba"
.global book_icon_16
book_icon_16:
.incbin "assets/branding/book-icon-16.rgba"
# Control Panel icons, 48x48 and 16x16 RGBA (scripts/make_settings_icon.py).
.global settings_icon_48
settings_icon_48:
.incbin "assets/branding/settings-icon-48.rgba"
.global settings_icon_16
settings_icon_16:
.incbin "assets/branding/settings-icon-16.rgba"
# Browser icons, 48x48 and 16x16 RGBA (scripts/make_web_icon.py).
.global web_icon_48
web_icon_48:
.incbin "assets/branding/web-icon-48.rgba"
.global web_icon_16
web_icon_16:
.incbin "assets/branding/web-icon-16.rgba"
# My Network icons, 48x48 and 16x16 RGBA (scripts/make_lan_icon.py).
.global lan_icon_48
lan_icon_48:
.incbin "assets/branding/lan-icon-48.rgba"
.global lan_icon_16
lan_icon_16:
.incbin "assets/branding/lan-icon-16.rgba"
# Calculator icons, 48x48 and 16x16 RGBA (scripts/make_calc_icon.py).
.global calc_icon_48
calc_icon_48:
.incbin "assets/branding/calc-icon-48.rgba"
.global calc_icon_16
calc_icon_16:
.incbin "assets/branding/calc-icon-16.rgba"
# Player icons, 48x48 and 16x16 RGBA (scripts/make_player_icon.py), 0.60.0.
.global player_icon_48
player_icon_48:
.incbin "assets/branding/player-icon-48.rgba"
.global player_icon_16
player_icon_16:
.incbin "assets/branding/player-icon-16.rgba"
# Ruth's icons, 48x48 and 16x16 RGBA (scripts/make_ruth_icon.py), 0.27.0.
.global ruth_icon_48
ruth_icon_48:
.incbin "assets/branding/ruth-icon-48.rgba"
.global ruth_icon_16
ruth_icon_16:
.incbin "assets/branding/ruth-icon-16.rgba"
# Title-bar icons for Files, the Console and message boxes (scripts/make_system_icons.py).
.global files_icon_16
files_icon_16:
.incbin "assets/branding/files-icon-16.rgba"
.global console_icon_16
console_icon_16:
.incbin "assets/branding/console-icon-16.rgba"
.global info_icon_16
info_icon_16:
.incbin "assets/branding/info-icon-16.rgba"
