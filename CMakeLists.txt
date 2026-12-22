zephyr_include_directories(include)

if(CONFIG_ZMK_BEHAVIOR_DIOD)
  target_include_directories(app PRIVATE src)
  target_sources(app PRIVATE src/behavior_diod.c)
endif()

if(CONFIG_DIOD_UI)
  target_include_directories(app PRIVATE src)
  target_sources(app PRIVATE src/diod_ui.c src/diod_render.c src/diod_font.c)
endif()
