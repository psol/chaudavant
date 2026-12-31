# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "trial.c"
                       PRIV_REQUIRES plug_link m5paper nvs_flash esp_timer esp_driver_gpio)
# Adresse Bluetooth de la seule prise à essayer, donnée à la compilation : -D PLUG_ADDRESS=0x...
if(DEFINED PLUG_ADDRESS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE "PLUG_ADDRESS=UINT64_C(${PLUG_ADDRESS})")
endif()
# Sans aucun geste, dès le démarrage : -D AUTO_START=1
if(AUTO_START)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AUTO_START=1)
endif()
