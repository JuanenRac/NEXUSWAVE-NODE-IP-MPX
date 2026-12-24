# NEXUSWAVE-FIRMWARE - the ESP-IDF side of the common base. Not yet run on a board.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

# The portable headers: firmware_base/core here, core/base in a node that carries a copy.
set(NEXUSWAVE_CORE "")
foreach(candidate "../../core" "../../core/base" "../../../core/base")
  if(NOT NEXUSWAVE_CORE AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/${candidate}/node_config.hpp")
    set(NEXUSWAVE_CORE "${candidate}")
  endif()
endforeach()

idf_component_register(SRCS "nexuswave_platform.cpp" "network.cpp" "services.cpp" "link.cpp" "panel.cpp"
                       EMBED_TXTFILES "panel.html" "panel.js" "panel.css" "pins_p4_eth.json"
                       INCLUDE_DIRS "." "${NEXUSWAVE_CORE}"
                       REQUIRES nvs_flash app_update esp_http_client
                       PRIV_REQUIRES esp_app_format esp_timer json mbedtls esp_eth esp_netif esp_event esp_http_server esp_driver_uart mqtt
                                     esp_https_server bootloader_support esp_hw_support)
