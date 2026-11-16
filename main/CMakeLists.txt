idf_component_register(SRCS 
    "main.c"
    "OTA/boot_rollback.c"
    "tg_bot/telegram_bot.c"
    "webserver/webserver.c"
    "wifi_manager/wifi_manager.c"
    "commands/commands_processing.c"
    "OTA/OTA.c"
    INCLUDE_DIRS "."
)

add_custom_target(html_minify ALL
    COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH= python ${PROJECT_DIR}/scripts/make_interface.py
    WORKING_DIRECTORY ${PROJECT_DIR}
    COMMENT "Minifying HTML and generating header file..."
)


add_dependencies(${COMPONENT_LIB} html_minify)