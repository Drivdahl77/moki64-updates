# MOKI 64 0.64.0: programs built with the kernel (built by scripts/build.py into build/userapps/).
.section .rodata
.global app_test_start
.global app_test_end
app_test_start:
.incbin "build/userapps/test.elf"
app_test_end:
.global app_calc_start
.global app_calc_end
app_calc_start:
.incbin "build/userapps/calc.elf"
app_calc_end:
.global app_game_start
.global app_game_end
app_game_start:
.incbin "build/userapps/solitaire.elf"
app_game_end:
# 0.74.0: finished programs whose source was lost (apps/finished/README.md)
.global app_hearts_start
.global app_hearts_end
app_hearts_start:
.incbin "apps/finished/HEARTS.APP"
app_hearts_end:
# 0.112.0
.global app_blackjack_start
.global app_blackjack_end
app_blackjack_start:
.incbin "build/userapps/blackjack.elf"
app_blackjack_end:
# 0.114.0
.global app_bowling_start
.global app_bowling_end
app_bowling_start:
.incbin "build/userapps/bowling.elf"
app_bowling_end:
.global app_flight_start
.global app_flight_end
app_flight_start:
.incbin "apps/finished/FLIGHT.APP"
app_flight_end:
.global app_browser_start
.global app_browser_end
app_browser_start:
.incbin "apps/finished/BROWSER.APP"
app_browser_end:
.global app_browser2_dif_start,app_browser2_dif_end
.balign 16
app_browser2_dif_start:
.incbin "apps/finished/BROWSER2.DIF"
app_browser2_dif_end:
.global app_bg_start
.global app_bg_end
app_bg_start:
.incbin "build/userapps/bg.elf"
app_bg_end:
.global app_bg2_start
.global app_bg2_end
app_bg2_start:
.incbin "build/userapps/bg2.elf"
app_bg2_end:
.global app_edit_start
.global app_edit_end
app_edit_start:
.incbin "build/userapps/edit.elf"
app_edit_end:
.global app_ws_start
.global app_ws_end
app_ws_start:
.incbin "build/userapps/ws.elf"
app_ws_end:
.global app_bk_start
.global app_bk_end
app_bk_start:
.incbin "build/userapps/bk.elf"
app_bk_end:
.global app_player_start
.global app_player_end
app_player_start:
.incbin "build/userapps/player.elf"
app_player_end:
.global app_studio_start
.global app_studio_end
app_studio_start:
.incbin "build/userapps/studio.elf"
app_studio_end:
.global app_web_start
.global app_web_end
app_web_start:
.incbin "build/userapps/web.elf"
app_web_end:
.global app_files_start
.global app_files_end
app_files_start:
.incbin "build/userapps/files.elf"
app_files_end:
.global app_lan_start
.global app_lan_end
app_lan_start:
.incbin "build/userapps/lan.elf"
app_lan_end:
.global app_settings_start
.global app_settings_end
app_settings_start:
.incbin "build/userapps/settings.elf"
app_settings_end:
.global app_console_start
.global app_console_end
app_console_start:
.incbin "build/userapps/console.elf"
app_console_end:
.global app_saver_start
.global app_saver_end
app_saver_start:
.incbin "build/userapps/saver.elf"
app_saver_end:
.global app_code_start
.global app_code_end
app_code_start:
.incbin "build/userapps/code.elf"
app_code_end:
.global app_hello_start
.global app_hello_end
app_hello_start:
.incbin "build/apps/HELLO.APP"
app_hello_end:
.global app_setlist_start
.global app_setlist_end
app_setlist_start:
.incbin "build/apps/SETLIST.APP"
app_setlist_end:
# the Dell Browser's program (0.108.0); what it runs on the Dell is inside it (apps/user/dell_web.S)
.global app_dell_start
.global app_dell_end
app_dell_start:
.incbin "build/userapps/dell.elf"
app_dell_end:
.section .note.GNU-stack,"",@progbits
