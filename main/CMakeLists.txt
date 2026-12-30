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

# The engine's files with our changes: a patched copy takes the place of each, the
# submodule stays as it is. A patch that does not fit stops the build. The copies
# keep their names, so linker.lf holds for them.
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
	idf_component_get_property(engine atari_st COMPONENT_LIB)
	idf_component_get_property(engine_dir atari_st COMPONENT_DIR)
	get_target_property(engine_sources ${engine} SOURCES)
	file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/engine)
	foreach(name IN ITEMS blitter buspos floppy mem st video)
		set(patch_file ${CMAKE_CURRENT_LIST_DIR}/../patches/esp32ste-${name}.patch)
		set(patched ${CMAKE_BINARY_DIR}/engine/${name}.c)
		execute_process(
			COMMAND patch --quiet --fuzz=0 --no-backup-if-mismatch -o ${patched}.new ${engine_dir}/${name}.c ${patch_file}
			RESULT_VARIABLE patch_failed)
		if(patch_failed)
			message(FATAL_ERROR "${patch_file} does not fit the engine's ${name}.c")
		endif()
		configure_file(${patched}.new ${patched} COPYONLY)
		set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${patch_file} ${engine_dir}/${name}.c)
		list(FILTER engine_sources EXCLUDE REGEX "(^|/)${name}\\.c$")
		list(APPEND engine_sources ${patched})
	endforeach()
	set_property(TARGET ${engine} PROPERTY SOURCES ${engine_sources})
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
