# SPDX-License-Identifier: MPL-2.0
#
# Tests sur l'hôte, sans ESP-IDF ni matériel :
#
#   cmake -S test/host -B build-host
#   cmake --build build-host
#   ctest --test-dir build-host --output-on-failure
#
# Un seul test : build-host/test_slots
# Remplacer les images de référence : cmake --build build-host --target update_references
#
# La méthode est dans specs/testing.md, le mode d'emploi des outils dans test/host/README.md.
cmake_minimum_required(VERSION 3.16)
project(chaudavant_host_tests C)

enable_testing()

get_filename_component(root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# -ffp-contract=off : sinon, quelques pixels des courbes changent d'un ordinateur à l'autre.
add_compile_options(-ffp-contract=off -fno-omit-frame-pointer)

# Débordements et calculs indéfinis font échouer le test.
option(SANITIZE "Détecter les débordements et les calculs indéfinis" ON)
if(SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# Code tiers, compilé sans nos avertissements.
add_library(third_party STATIC support/unity_output.c third_party/unity/unity.c third_party/cjson/cJSON.c third_party/lodepng/lodepng.c)
target_include_directories(third_party SYSTEM PUBLIC third_party/unity third_party/cjson third_party/lodepng)
target_compile_definitions(third_party PUBLIC UNITY_SUPPORT_64
    UNITY_OUTPUT_CHAR=unity_output_char "UNITY_OUTPUT_CHAR_HEADER_DECLARATION=unity_output_char(int c)")

# Outils des tests.
add_library(host_tools STATIC
    support/sim_clock.c
    support/sim_plug.c
    support/sim_screen.c
    support/random_runs.c
    support/reference.c
    support/scenario.c)
target_include_directories(host_tools PUBLIC support)
target_compile_options(host_tools PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(host_tools PRIVATE
    REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references"
    DIFFERENCE_DIR="${CMAKE_CURRENT_BINARY_DIR}/differences")
target_link_libraries(host_tools PUBLIC third_party m)

# add_host_test(<nom> SOURCES <fichiers> [INCLUDES <dossiers>] [OPTIONS <options de compilation>])
#
# Crée un exécutable avec le test, le code du produit qu'il vérifie et les outils, et l'ajoute à ctest.
function(add_host_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;INCLUDES;OPTIONS" ${ARGN})
    add_executable(${name} ${ARG_SOURCES})
    target_include_directories(${name} PRIVATE ${ARG_INCLUDES})
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror ${ARG_OPTIONS})
    target_link_libraries(${name} PRIVATE host_tools)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# Tests du produit -----------------------------------------------------------------------------

set(slots ${root}/components/slots)
set(local_time ${root}/components/local_time)
add_host_test(test_slots
    SOURCES test_slots.c ${slots}/slots.c
    INCLUDES ${slots}/include)
add_host_test(test_program
    SOURCES test_program.c ${slots}/slots.c ${slots}/program.c
    INCLUDES ${slots}/include)
add_host_test(test_schedule
    SOURCES test_schedule.c ${slots}/slots.c ${slots}/program.c ${slots}/schedule.c ${local_time}/local_time.c
    INCLUDES ${slots}/include ${local_time}/include)
add_host_test(test_plug_check
    SOURCES test_plug_check.c ${slots}/slots.c ${slots}/program.c ${slots}/schedule.c ${slots}/plug_record.c
        ${slots}/plug_check.c ${local_time}/local_time.c
    INCLUDES ${slots}/include ${local_time}/include)
add_host_test(test_local_time
    SOURCES test_local_time.c ${local_time}/local_time.c
    INCLUDES ${local_time}/include)
set(journal ${root}/components/journal)
add_host_test(test_journal
    SOURCES test_journal.c ${journal}/journal_event.c ${slots}/slots.c ${slots}/program.c
        ${slots}/schedule.c ${slots}/plug_record.c ${slots}/plug_check.c ${local_time}/local_time.c
    INCLUDES ${journal}/include ${slots}/include ${local_time}/include)
add_host_test(test_journal_files
    SOURCES test_journal_files.c ${journal}/journal_files.c ${journal}/journal_event.c ${slots}/slots.c
        ${slots}/program.c ${slots}/schedule.c ${slots}/plug_record.c ${slots}/plug_check.c
        ${local_time}/local_time.c
    INCLUDES ${journal}/include ${slots}/include ${local_time}/include)

set(actions ${root}/components/actions)
add_host_test(test_action_queue
    SOURCES test_action_queue.c ${actions}/action_queue.c
    INCLUDES ${actions}/include)
set(clock ${root}/components/clock)
add_host_test(test_clock
    SOURCES test_clock.c ${clock}/clock_check.c ${clock}/rtc_registers.c ${local_time}/local_time.c
    INCLUDES ${clock}/include ${slots}/include ${local_time}/include)
set(network_entry ${root}/components/network_entry)
add_host_test(test_network_dialog
    SOURCES test_network_dialog.c ${network_entry}/network_dialog.c ${network_entry}/line_input.c
        ${local_time}/local_time.c
    INCLUDES ${network_entry}/include ${root}/components/network/include ${local_time}/include)

# La logique du contrôleur : app_scene remplace la boucle principale et la prise.
set(app ${root}/components/app)
foreach(name test_transition test_transition_table test_app_random test_view test_change_feedback)
    add_host_test(${name}
        SOURCES ${name}.c app_scene.c ${app}/app_state.c ${app}/deadline.c ${app}/derived.c ${app}/history.c
            ${app}/transition.c ${app}/view.c ${clock}/clock_check.c ${slots}/slots.c ${slots}/program.c
            ${slots}/schedule.c ${slots}/plug_record.c ${slots}/plug_check.c ${local_time}/local_time.c
        INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${app}/include ${actions}/include ${clock}/include ${slots}/include
            ${local_time}/include)
endforeach()

# Le dessin.
set(paint ${root}/components/paint)
set(paint_sources ${paint}/shapes.c ${paint}/text.c ${paint}/page_changes.c ${paint}/third_party/inter/font_inter.c
    ${paint}/third_party/dm_sans/font_dm_sans.c)
add_host_test(test_paint
    SOURCES test_paint.c ${paint_sources}
    INCLUDES ${paint}/include)
set(paper ${root}/components/paper)
add_host_test(test_panel_rows
    SOURCES test_panel_rows.c ${paper}/panel_rows.c ${paint_sources}
    INCLUDES ${paper} ${paint}/include)

set(screen ${root}/components/screen)
set(screen_sources ${screen}/screen.c ${screen}/targets.c ${screen}/ring.c ${screen}/lanes.c ${screen}/slots_around.c
    ${screen}/week.c ${screen}/center.c ${screen}/band.c ${screen}/button.c ${screen}/sheet.c ${screen}/logo.c ${screen}/dial.c ${screen}/dial_image.c)
set(screen_includes ${screen}/include ${paint}/include ${app}/include ${actions}/include ${clock}/include
    ${slots}/include ${local_time}/include)
add_host_test(test_screen
    SOURCES test_screen.c ${screen_sources} ${paint_sources} ${slots}/slots.c ${slots}/program.c
        ${local_time}/local_time.c
    INCLUDES ${screen_includes})
add_host_test(test_dial
    SOURCES test_dial.c ${screen_sources} ${paint_sources} ${slots}/slots.c ${slots}/program.c
        ${local_time}/local_time.c
    INCLUDES ${screen_includes})
target_compile_definitions(test_dial PRIVATE STROKE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/strokes")
# Chaque dessin passe d'abord par le test, qui mesure la distance entre les textes et le reste.
add_host_test(test_screen_legibility
    SOURCES test_screen_legibility.c ${screen_sources} ${paint_sources} ${slots}/slots.c ${slots}/program.c
        ${local_time}/local_time.c
    INCLUDES ${screen_includes})
foreach(function paint_clear paint_rect paint_rounded paint_box paint_sector paint_ring paint_image paint_text
        paint_text_arc)
    target_link_options(test_screen_legibility PRIVATE "-Wl,--wrap=${function}")
endforeach()

set(app_sources ${app}/app_state.c ${app}/deadline.c ${app}/derived.c ${app}/history.c ${app}/transition.c ${app}/view.c
    ${clock}/clock_check.c ${slots}/slots.c ${slots}/program.c ${slots}/schedule.c ${slots}/plug_record.c
    ${slots}/plug_check.c ${local_time}/local_time.c)
set(main_loop ${root}/components/main_loop)
set(day_screen ${root}/trials/day_screen/main)
add_host_test(test_main_loop
    SOURCES test_main_loop.c ${main_loop}/loop.c ${main_loop}/journal_note.c ${day_screen}/fake_plug.c ${actions}/action_queue.c ${screen_sources}
        ${paint_sources} ${app_sources}
    INCLUDES ${main_loop} ${main_loop}/include ${day_screen} ${journal}/include ${root}/components/network/include
        ${screen_includes})

# La feuille, de la logique au dessin. Chaque texte dessiné passe d'abord par le test.
add_host_test(test_sheet
    SOURCES test_sheet.c app_scene.c ${screen_sources} ${paint_sources} ${app_sources}
    INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${screen_includes})
target_link_options(test_sheet PRIVATE "-Wl,--wrap=paint_text")

# Les échanges avec la prise simulée, avec la vraie logique du contrôleur.
set(plug ${root}/components/plug)
set(plug_entry ${root}/components/plug_entry)
set(saved_state ${root}/components/saved_state)
foreach(name test_plug_exchange test_provisioning test_sync)
    add_host_test(${name}
        SOURCES ${name}.c plug_scene.c ${saved_state}/saved_state.c ${plug}/plug_commands.c ${plug}/plug_exchange.c ${plug}/provisioning.c
            ${plug_entry}/plug_dialog.c ${network_entry}/line_input.c ${journal}/journal_event.c
            ${root}/components/network/network_failure.c ${app_sources}
        INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${saved_state}/include ${plug}/include ${plug_entry}/include ${network_entry}/include
            ${root}/components/network/include ${journal}/include ${app}/include ${actions}/include ${clock}/include
            ${slots}/include ${local_time}/include)
endforeach()

add_host_test(test_saved_state
    SOURCES test_saved_state.c ${saved_state}/saved_state.c ${app_sources}
    INCLUDES ${saved_state}/include ${app}/include ${actions}/include ${clock}/include ${slots}/include
        ${local_time}/include)

set(slot_entry ${root}/components/slot_entry)
set(slot_console ${root}/components/slot_console)
add_host_test(test_slot_entry
    SOURCES test_slot_entry.c app_scene.c ${slot_entry}/slot_entry.c ${slot_console}/slot_dialog.c
        ${network_entry}/line_input.c ${app_sources}
    INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${slot_entry}/include ${slot_console}/include ${network_entry}/include
        ${app}/include ${actions}/include ${clock}/include ${slots}/include ${local_time}/include)

# Exemples et tests des outils --------------------------------------------------------------------

add_host_test(test_tools SOURCES examples/test_tools.c)
target_compile_definitions(test_tools PRIVATE
    REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/references"
    WORK_DIR="${CMAKE_CURRENT_BINARY_DIR}/self_test")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/self_test")
add_host_test(test_sim_plug SOURCES examples/test_sim_plug.c)

# Les essais de la vraie prise, sur la prise simulée. -Wno-unused-parameter : ESP-IDF ne donne pas cet avertissement.
set(plug_schedule ${root}/trials/plug_schedule/main)
add_host_test(test_plug_trials
    SOURCES examples/test_plug_trials.c ${plug_schedule}/trial.c
    INCLUDES examples/fake_esp ${plug_schedule} ${root}/trials/plug_ble/components/plug_link/include
    OPTIONS -Wno-unused-parameter)

set(plug_revision ${root}/trials/plug_revision/main)
add_host_test(test_plug_revision
    SOURCES examples/test_plug_revision.c ${plug_revision}/trial.c
    INCLUDES examples/fake_esp ${plug_revision} ${root}/trials/plug_ble/components/plug_link/include)

# Un firmware entier, sans matériel.
set(screen_layouts ${root}/trials/screen_layouts)
set(gestures ${root}/trials/time_controls/main)
add_host_test(test_screen_layouts
    SOURCES examples/test_screen_layouts.c
        ${screen_layouts}/main/main.c ${screen_layouts}/main/view.c ${screen_layouts}/main/plan.c
        ${screen_layouts}/main/paint.c ${screen_layouts}/main/cat.c ${gestures}/gesture.c
        ${screen_layouts}/third_party/inter/font_inter.c ${screen_layouts}/third_party/dm_sans/font_dm_sans.c
    INCLUDES examples/fake_esp ${screen_layouts}/main ${gestures} ${root}/trials/screen_speed/main
    OPTIONS -Wno-unused-parameter -Wno-sign-compare)

# Remplace les images de référence par celles que les tests dessinent. À relire avant de commiter.
add_custom_target(update_references
    COMMAND ${CMAKE_COMMAND} -E env UPDATE_REFERENCES=1 ${CMAKE_CTEST_COMMAND} --output-on-failure
    COMMENT "Remplacement des images de référence"
    USES_TERMINAL VERBATIM)
