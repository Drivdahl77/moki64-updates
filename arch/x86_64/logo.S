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
# The icon view of Files (tools/make_file_icons.py), 0.97.0
.global fi_folder
fi_folder:
.incbin "assets/branding/fi-folder.rgba"
.global fi_file
fi_file:
.incbin "assets/branding/fi-file.rgba"
.global fi_text
fi_text:
.incbin "assets/branding/fi-text.rgba"
.global fi_sheet
fi_sheet:
.incbin "assets/branding/fi-sheet.rgba"
.global fi_music
fi_music:
.incbin "assets/branding/fi-music.rgba"
.global fi_picture
fi_picture:
.incbin "assets/branding/fi-picture.rgba"
.global fi_code
fi_code:
.incbin "assets/branding/fi-code.rgba"
.global fi_pdf
fi_pdf:
.incbin "assets/branding/fi-pdf.rgba"
.global fi_program
fi_program:
.incbin "assets/branding/fi-program.rgba"
.global fi_mokicode
fi_mokicode:
.incbin "assets/branding/fi-mokicode.rgba"
.global fi_console
fi_console:
.incbin "assets/branding/fi-console.rgba"
.global fi_studio
fi_studio:
.incbin "assets/branding/fi-studio.rgba"
.global fi_navigator
fi_navigator:
.incbin "assets/branding/fi-navigator.rgba"
.global fi_solitaire
fi_solitaire:
.incbin "assets/branding/fi-solitaire.rgba"
.global fi_blackjack
fi_blackjack:
.incbin "assets/branding/fi-blackjack.rgba"
.global fi_bowling
fi_bowling:
.incbin "assets/branding/fi-bowling.rgba"
.global fi_hearts
fi_hearts:
.incbin "assets/branding/fi-hearts.rgba"
.global fi_flight
fi_flight:
.incbin "assets/branding/fi-flight.rgba"
.global fi_saver
fi_saver:
.incbin "assets/branding/fi-saver.rgba"

# The boot loader for the rescue thumb drive (kernel/imager.inc)
.global limine_efi
.global limine_efi_end
limine_efi:
.incbin "third_party/limine/BOOTX64.EFI"
limine_efi_end:
