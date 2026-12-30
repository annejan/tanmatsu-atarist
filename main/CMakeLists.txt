# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
idf_component_register(
	SRCS
		"../frame/main.c"
		"../frame/entry.c"
		"../frame/start.c"
		"../frame/badge.c"
		"app.c"
		"control.c"
		"../frame/disks.c"
		"../frame/drives.c"
		"../frame/gamemenu.c"
		"machine.c"
		"../frame/padmouse.c"
		"../frame/safefile.c"
		"settings.c"
		"stmenu.c"
		"../frame/zip.c"
		"../frame/script.c"
		"../frame/settingsfile.c"
		"../frame/toast.c"
	PRIV_REQUIRES
		esp_app_format
		esp_timer
		fatfs
		nvs_flash
		badge-bsp
		atari_st
		tpk_badge_hid
		tpk_display
		tpk_audio
		tpk_audio_ring
		tpk_sdlog
		tpk_crashlog
		tpk_heartbeat
		tpk_menu
	LDFRAGMENTS
		"linker.lf"
	INCLUDE_DIRS
		"."
		"../frame"
)
if(APP_TEST)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_TEST=1 LOG_LOCAL_LEVEL=ESP_LOG_INFO)
endif()
if(APP_RELEASE)
	# Only warnings, and only in the start after a crash: main.c.
	target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_RELEASE=1 LOG_LOCAL_LEVEL=ESP_LOG_WARN)
endif()
if(APP_TEST)
	# The heartbeat's line, and what the machine says about its disks.
	foreach(name tpk_heartbeat atari_st)
		idf_component_get_property(lib ${name} COMPONENT_LIB)
		target_compile_definitions(${lib} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_INFO)
	endforeach()
endif()
if(APP_TEST OR APP_RELEASE)
	# The report of a crash, with the log of all other components left out.
	idf_component_get_property(crashlog tpk_crashlog COMPONENT_LIB)
	target_compile_definitions(${crashlog} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_WARN)
endif()

if(APP_PAD GREATER 0)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE APP_PAD=${APP_PAD} APP_PAD_TEXT="${APP_PAD}")
	target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-u,app_pad" "-Wl,-u,app_pad_data")
endif()
target_link_libraries(${COMPONENT_LIB} INTERFACE
	# entry.c runs before ESP-IDF's own start-up code.
	"-Wl,-e,frame_call_start_cpu0" "-Wl,-u,frame_call_start_cpu0"
	# Musashi's FPU, and SoftFloat with it, stays out: machine.c.
	"-Wl,--wrap=m68040_fpu_op0" "-Wl,--wrap=m68040_fpu_op1"
	# The keyboard processor's rules that the engine lacks: machine.c.
	"-Wl,--wrap=acia_write")
