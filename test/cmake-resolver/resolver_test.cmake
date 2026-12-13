# Standalone tests for the BTstack CMake source-group resolver.
#
# Run directly with:
#   cmake -P test/cmake-resolver/resolver_test.cmake

get_filename_component(BTSTACK_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
include("${BTSTACK_ROOT}/tool/cmake/BTstack.cmake")

# btstack_declare_application writes its declarations to the caller scope. A macro
# preserves this script's scope while loading the manifest.
macro(load_example_requirements)
    include("${BTSTACK_ROOT}/example/requirements.cmake")
endmacro()
load_example_requirements()
include("${CMAKE_CURRENT_LIST_DIR}/application/requirements.cmake")

function(expect_failure mode expected_diagnostic)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DTEST_MODE=${mode}" "-P" "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    if(result EQUAL 0)
        message(FATAL_ERROR "Resolver ${mode} test unexpectedly succeeded")
    endif()

    set(diagnostic "${output}${error}")
    string(FIND "${diagnostic}" "${expected_diagnostic}" diagnostic_index)
    if(diagnostic_index EQUAL -1)
        message(FATAL_ERROR
            "Resolver ${mode} test failed without the expected diagnostic: ${expected_diagnostic}\n"
            "Actual output:\n${diagnostic}")
    endif()
endfunction()

if(DEFINED TEST_MODE)
    if(TEST_MODE STREQUAL "unknown")
        btstack_resolve_groups(resolved GROUPS missing-group)
    elseif(TEST_MODE STREQUAL "cycle")
        # classic-rfcomm -> l2cap -> core. Add the final edge only for this test.
        set(btstack_group_dependencies_core classic-rfcomm)
        btstack_resolve_groups(resolved GROUPS classic-rfcomm)
    elseif(TEST_MODE STREQUAL "conditional_cycle")
        set(btstack_group_conditional_dependencies_core ENABLE_TEST l2cap)
        btstack_resolve_groups(resolved GROUPS l2cap CONFIGURATION_MACROS ENABLE_TEST)
    elseif(TEST_MODE STREQUAL "conditional_invalid")
        set(btstack_group_conditional_dependencies_core ENABLE_TEST)
        btstack_resolve_groups(resolved GROUPS core)
    elseif(TEST_MODE STREQUAL "conditional_unknown")
        set(btstack_group_conditional_dependencies_core ENABLE_TEST missing-group)
        btstack_resolve_groups(resolved GROUPS core)
    elseif(TEST_MODE STREQUAL "no_port_filter")
        btstack_filter_applications_for_port(selected CANDIDATES project_counter)
    elseif(TEST_MODE STREQUAL "no_port_capability")
        btstack_declare_port_capability(CAPABILITY audio GROUPS core)
    elseif(TEST_MODE STREQUAL "local_group_duplicate")
        btstack_declare_port(test-port)
        btstack_declare_port_source_group(NAME core SOURCES src/hci.c)
    elseif(TEST_MODE STREQUAL "local_group_unknown_dependency")
        btstack_declare_port(test-port)
        btstack_declare_port_source_group(NAME test-local SOURCES src/hci.c DEPENDS missing-group)
    elseif(TEST_MODE STREQUAL "local_group_bad_path")
        btstack_declare_port(test-port)
        btstack_declare_port_source_group(NAME test-local SOURCES ../outside.c)
    elseif(TEST_MODE STREQUAL "no_port_configuration")
        btstack_configure_port(CONFIG "unused.h")
    elseif(TEST_MODE STREQUAL "no_port_library")
        btstack_add_application_library(TARGET test_library APPLICATION project_counter)
    elseif(TEST_MODE STREQUAL "no_port_baseline")
        btstack_declare_port(test-port)
        btstack_add_application_library(TARGET test_library APPLICATION project_counter)
    elseif(TEST_MODE STREQUAL "unknown_port")
        btstack_declare_port(test-port)
        btstack_filter_applications_for_port(selected PORT missing-port CANDIDATES project_counter)
    else()
        message(FATAL_ERROR "Unknown resolver test mode: ${TEST_MODE}")
    endif()
else()
    btstack_declare_port(local-group-test)
    btstack_declare_port_source_group(NAME test-local
        SOURCES port/esp32/components/btstack/hci_transport_esp32_vhci.c
        DEPENDS ring-buffer
        INCLUDE_DIRECTORIES port/esp32/components/btstack/include)
    btstack_resolve_groups(local_groups GROUPS test-local)
    btstack_collect_sources(local_sources GROUPS ${local_groups})
    btstack_collect_include_directories(local_includes GROUPS test-local)
    if(NOT "ring-buffer" IN_LIST local_groups OR
       NOT "${BTSTACK_ROOT}/src/btstack_ring_buffer.c" IN_LIST local_sources OR
       NOT "${BTSTACK_ROOT}/port/esp32/components/btstack/hci_transport_esp32_vhci.c" IN_LIST local_sources OR
       NOT "${BTSTACK_ROOT}/port/esp32/components/btstack/include" IN_LIST local_includes)
        message(FATAL_ERROR "Port-local group resolution failed: ${local_groups}; ${local_sources}; ${local_includes}")
    endif()
    expect_failure(local_group_duplicate "already registered")
    expect_failure(local_group_unknown_dependency "Unknown dependency")
    expect_failure(local_group_bad_path "relative to the BTstack root")
    btstack_get_application_property(project_sources project_counter SOURCES)
    btstack_get_application_property(project_gatt project_counter GATT_DB)
    set(expected_project_sources
        "${CMAKE_CURRENT_LIST_DIR}/application/src/main.c"
        "${BTSTACK_ROOT}/example/gatt_counter.c")
    if(NOT "${project_sources}" STREQUAL "${expected_project_sources}" OR
       NOT "${project_gatt}" STREQUAL "${CMAKE_CURRENT_LIST_DIR}/application/gatt/service.gatt")
        message(FATAL_ERROR "Unexpected project application paths: ${project_sources}; ${project_gatt}")
    endif()
    macro(declare_test_audio_port)
        btstack_declare_port(test-audio)
        btstack_set_port_configuration_macros(test-audio ENABLE_BLE)
        btstack_declare_port_capability(test-audio
            CAPABILITY audio
            GROUPS platform-posix-audio-portaudio)
    endmacro()
    declare_test_audio_port()
    macro(declare_test_led_port)
        btstack_declare_port(test-led)
        btstack_declare_port_capability(test-led
            CAPABILITY led
            PUBLIC_INCLUDE_DIRECTORIES "${BTSTACK_ROOT}/platform/embedded")
    endmacro()
    declare_test_led_port()
    macro(declare_test_le_port)
        btstack_declare_port(test-le)
        btstack_set_port_configuration_macros(test-le
            ENABLE_BLE
            ENABLE_LE_PERIPHERAL)
    endmacro()
    declare_test_le_port()
    btstack_filter_applications_for_port(project_candidates PORT test-le CANDIDATES project_counter)
    if(NOT "${project_candidates}" STREQUAL "project_counter")
        message(FATAL_ERROR "Project application was not selected: ${project_candidates}")
    endif()
    macro(declare_test_classic_port)
        btstack_declare_port(test-classic)
        btstack_set_port_configuration_macros(test-classic ENABLE_CLASSIC)
    endmacro()
    declare_test_classic_port()
    btstack_resolve_groups(rtt_stdin_groups GROUPS platform-embedded-stdin)
    btstack_resolve_groups(rtt_dump_groups GROUPS platform-embedded-hci-dump-segger-rtt)
    foreach(group IN ITEMS third-party-segger-rtt-core third-party-segger-rtt-printf third-party-segger-rtt-syscalls)
        if(group IN_LIST rtt_stdin_groups OR group IN_LIST rtt_dump_groups)
            message(FATAL_ERROR "RTT adapter unexpectedly selects ${group}; ports must choose RTT sources")
        endif()
    endforeach()
    if(NOT "${btstack_sources_third_party_segger_rtt_core}" STREQUAL "3rd-party/segger-rtt/SEGGER_RTT.c" OR
       NOT "${btstack_sources_third_party_segger_rtt_printf}" STREQUAL "3rd-party/segger-rtt/SEGGER_RTT_printf.c" OR
       NOT "${btstack_sources_third_party_segger_rtt_syscalls}" STREQUAL "3rd-party/segger-rtt/SEGGER_RTT_Syscalls_GCC.c")
        message(FATAL_ERROR "RTT core, printf and syscalls must be separate source groups")
    endif()
    btstack_declare_application(test_bnep_lwip SOURCES "${BTSTACK_ROOT}/example/spp_counter.c" NEEDS bnep-lwip)
    btstack_declare_port(test-lwip-bundled)
    btstack_set_port_configuration_macros(test-lwip-bundled ENABLE_CLASSIC)
    btstack_declare_port_capability(test-lwip-bundled CAPABILITY lwip GROUPS third-party-lwip lwip-platform
        PUBLIC_INCLUDE_DIRECTORIES "${BTSTACK_ROOT}/3rd-party/lwip/core/src/include")
    btstack_declare_port(test-lwip-external)
    btstack_set_port_configuration_macros(test-lwip-external ENABLE_CLASSIC)
    btstack_declare_port_capability(test-lwip-external CAPABILITY lwip
        PUBLIC_INCLUDE_DIRECTORIES /external/lwip/include LINK_LIBRARIES external_lwip)
    btstack_filter_examples_for_port(without_lwip PORT test-classic CANDIDATES test_bnep_lwip)
    btstack_filter_examples_for_port(with_lwip PORT test-lwip-bundled CANDIDATES test_bnep_lwip)
    if(without_lwip OR NOT "${with_lwip}" STREQUAL "test_bnep_lwip")
        message(FATAL_ERROR "Transitive lwIP capability was not used for selection")
    endif()
    btstack_resolve_example_for_port(test-lwip-bundled test_bnep_lwip bundled_groups unused_config)
    btstack_resolve_example_for_port(test-lwip-external test_bnep_lwip external_groups unused_config)
    btstack_collect_example_port_public_include_directories(external_includes test-lwip-external test_bnep_lwip)
    btstack_collect_example_port_provider_property(external_libraries test-lwip-external test_bnep_lwip link_libraries)
    if(NOT "classic-bnep" IN_LIST external_groups OR NOT "third-party-lwip" IN_LIST bundled_groups OR
       NOT "lwip-platform" IN_LIST bundled_groups OR "lwip-platform" IN_LIST external_groups OR
       "third-party-lwip" IN_LIST external_groups OR NOT "${external_includes}" STREQUAL "/external/lwip/include" OR
       NOT "${external_libraries}" STREQUAL "external_lwip")
        message(FATAL_ERROR "lwIP provider resolution failed")
    endif()
    if("platform/lwip/port/sys_arch.c" IN_LIST btstack_sources_third_party_lwip OR
       "platform/lwip/port" IN_LIST btstack_include_directories_third_party_lwip OR
       NOT "platform/lwip/port/sys_arch.c" IN_LIST btstack_sources_lwip_platform)
        message(FATAL_ERROR "Bundled lwIP must not include the BTstack system integration")
    endif()
    btstack_filter_examples_for_port(pan_without_services PORT test-lwip-bundled
        CANDIDATES pan_lwip_http_server)
    btstack_declare_port_capability(test-lwip-bundled CAPABILITY lwip-httpd-service GROUPS lwip-httpd)
    btstack_filter_examples_for_port(pan_without_dhcp PORT test-lwip-bundled
        CANDIDATES pan_lwip_http_server)
    btstack_declare_port_capability(test-lwip-bundled CAPABILITY lwip-dhcp-service GROUPS lwip-dhcp-server)
    btstack_filter_examples_for_port(pan_with_services PORT test-lwip-bundled
        CANDIDATES pan_lwip_http_server)
    if(pan_without_services OR pan_without_dhcp OR NOT "${pan_with_services}" STREQUAL "pan_lwip_http_server")
        message(FATAL_ERROR "PAN HTTP example must require lwIP HTTP and DHCP services")
    endif()
    set(btstack_current_port test-classic)
    btstack_set_port_configuration_macros(ENABLE_CLASSIC)
    btstack_set_port_configuration_macros(PORT test-le ENABLE_BLE ENABLE_LE_PERIPHERAL)
    if(NOT "${btstack_current_port}" STREQUAL "test-classic" OR
       NOT "${btstack_port_test_classic_configuration_macros}" STREQUAL "ENABLE_CLASSIC")
        message(FATAL_ERROR "Configuration registration changed the default port")
    endif()
    function(check_nested_port_scope)
        btstack_declare_port(nested-port)
        if(NOT "${btstack_current_port}" STREQUAL "nested-port")
            message(FATAL_ERROR "Nested declaration did not select its port")
        endif()
    endfunction()
    check_nested_port_scope()
    if(NOT "${btstack_current_port}" STREQUAL "test-classic")
        message(FATAL_ERROR "Nested port declaration changed the caller's current port")
    endif()

    # The most recently declared port is the default; an explicit port still
    # selects a different registered configuration without changing it.
    btstack_filter_applications_for_port(default_selected CANDIDATES project_counter)
    if(default_selected)
        message(FATAL_ERROR "Classic default unexpectedly selected an LE application")
    endif()
    btstack_filter_applications_for_port(explicit_selected PORT test-le CANDIDATES project_counter)
    if(NOT "${explicit_selected}" STREQUAL "project_counter")
        message(FATAL_ERROR "Explicit port selection failed: ${explicit_selected}")
    endif()
    btstack_resolve_application_for_port(project_counter implicit_groups implicit_config)
    btstack_resolve_application_for_port(project_counter explicit_groups explicit_config PORT test-le)
    if(NOT "${implicit_groups}" STREQUAL "${explicit_groups}")
        message(FATAL_ERROR "Implicit application resolution returned different groups")
    endif()
    btstack_declare_port_capability(CAPABILITY test-capability GROUPS core)
    if(NOT btstack_port_test_classic_provider_test_capability_declared)
        message(FATAL_ERROR "Capability was not registered for the default port")
    endif()

    btstack_collect_public_include_directories(public_include_directories)
    set(expected_public_include_directories
        "${BTSTACK_ROOT}/src"
        "${BTSTACK_ROOT}/3rd-party/bluedroid/decoder/include"
        "${BTSTACK_ROOT}/3rd-party/bluedroid/encoder/include"
        "${BTSTACK_ROOT}/3rd-party/hxcmod-player"
        "${BTSTACK_ROOT}/3rd-party/lc3-google/include"
        "${BTSTACK_ROOT}/3rd-party/yxml"
    )
    if(NOT "${public_include_directories}" STREQUAL "${expected_public_include_directories}")
        message(FATAL_ERROR
            "Unexpected public include directories: ${public_include_directories}")
    endif()

    btstack_collect_consumer_include_directories(run_loop_includes
        GROUPS platform-embedded-run-loop platform-posix-run-loop)
    set(expected_run_loop_includes "${BTSTACK_ROOT}/platform/embedded;${BTSTACK_ROOT}/platform/posix")
    if(NOT "${run_loop_includes}" STREQUAL "${expected_run_loop_includes}")
        message(FATAL_ERROR "Unexpected run loop consumer includes: ${run_loop_includes}")
    endif()

    btstack_resolve_example_for_port(test-led led_counter
        led_counter_groups led_counter_configurations)
    if(NOT "${led_counter_groups}" STREQUAL "core")
        message(FATAL_ERROR "Unexpected led_counter source groups: ${led_counter_groups}")
    endif()
    btstack_collect_example_port_public_include_directories(led_include_directories
        test-led led_counter)
    if(NOT "${led_include_directories}" STREQUAL "${BTSTACK_ROOT}/platform/embedded")
        message(FATAL_ERROR "Unexpected LED provider includes: ${led_include_directories}")
    endif()

    # A BLE-only configuration selects LE examples, while Classic examples
    # and examples needing an unavailable port provider are omitted.
    btstack_filter_examples_for_port(le_examples
        PORT test-le
        CANDIDATES spp_counter gatt_counter audio_duplex led_counter)
    if(NOT "${le_examples}" STREQUAL "gatt_counter")
        message(FATAL_ERROR "Unexpected LE-only example selection: ${le_examples}")
    endif()

    # Baseline groups are pruned to the active port configuration. This keeps
    # port CMakeLists.txt declarative while allowing main.c to guard optional
    # feature setup with the same ENABLE_* macros.
    btstack_filter_groups_for_port(classic_base_groups
        PORT test-classic
        GROUPS core ble-core le-device-db-tlv link-key-db-tlv)
    if(NOT "${classic_base_groups}" STREQUAL "core;link-key-db-tlv")
        message(FATAL_ERROR "Unexpected Classic baseline group selection: ${classic_base_groups}")
    endif()

    # LE Audio requires ISO support in addition to an otherwise available
    # audio provider and BLE configuration.
    btstack_filter_examples_for_port(le_audio_examples
        PORT test-audio
        CANDIDATES le_audio_broadcast_sink_lite)
    if(le_audio_examples)
        message(FATAL_ERROR "LE Audio was selected without ENABLE_LE_ISOCHRONOUS_STREAMS")
    endif()

    btstack_resolve_groups(resolved GROUPS classic-rfcomm)
    if(NOT "${resolved}" STREQUAL "core;l2cap;classic-rfcomm")
        message(FATAL_ERROR "Unexpected resolver closure: ${resolved}")
    endif()

    btstack_resolve_groups(audio_without_mod GROUPS audio-player)
    btstack_resolve_groups(audio_with_mod GROUPS audio-player CONFIGURATION_MACROS ENABLE_MODPLAYER)
    if("third-party-hxcmod" IN_LIST audio_without_mod OR NOT "third-party-hxcmod" IN_LIST audio_with_mod)
        message(FATAL_ERROR "Conditional MOD player dependency is incorrect: ${audio_without_mod} / ${audio_with_mod}")
    endif()
    list(FIND audio_with_mod third-party-hxcmod mod_index)
    list(FIND audio_with_mod audio-player player_index)
    if(NOT mod_index LESS player_index)
        message(FATAL_ERROR "Conditional dependency must precede its dependent: ${audio_with_mod}")
    endif()
    set(btstack_group_conditional_dependencies_ring_buffer
        ENABLE_TEST base64 HAVE_TEST fsm)
    btstack_resolve_groups(test_conditional GROUPS audio-player CONFIGURATION_MACROS ENABLE_TEST HAVE_TEST)
    foreach(group IN ITEMS base64 fsm)
        if(NOT group IN_LIST test_conditional)
            message(FATAL_ERROR "Missing transitive conditional group ${group}: ${test_conditional}")
        endif()
    endforeach()
    set(btstack_group_conditional_dependencies_ring_buffer ENABLE_TEST classic-rfcomm)
    btstack_collect_group_configuration_requirements(test_requirements
        GROUPS audio-player CONFIGURATION_MACROS ENABLE_TEST)
    if(NOT "ENABLE_CLASSIC" IN_LIST test_requirements)
        message(FATAL_ERROR "Conditional dependency requirements were not collected: ${test_requirements}")
    endif()
    unset(btstack_group_conditional_dependencies_ring_buffer)
    expect_failure(conditional_cycle "Cyclic BTstack source-group dependencies")
    expect_failure(conditional_invalid "must be macro/group pairs")
    expect_failure(conditional_unknown "Unknown conditional dependency")

    if(NOT "${btstack_group_dependencies_ble_all}" STREQUAL "gatt;gatt-services;mesh;le-audio-core")
        message(FATAL_ERROR "Unexpected ble-all dependencies: ${btstack_group_dependencies_ble_all}")
    endif()
    btstack_resolve_groups(ble_all_groups GROUPS ble-all)
    foreach(group IN ITEMS gatt gatt-services mesh le-audio-core ble-core ble-all)
        if(NOT group IN_LIST ble_all_groups)
            message(FATAL_ERROR "ble-all did not resolve ${group}: ${ble_all_groups}")
        endif()
    endforeach()
    foreach(aggregate IN ITEMS gatt third-party-lwip platform-posix-audio platform-posix)
        string(REPLACE "-" "_" suffix "${aggregate}")
        if(btstack_sources_${suffix})
            message(FATAL_ERROR "${aggregate} must not own sources")
        endif()
        btstack_resolve_groups(aggregate_groups GROUPS ${aggregate})
        foreach(group IN LISTS btstack_group_dependencies_${suffix})
            if(NOT group IN_LIST aggregate_groups)
                message(FATAL_ERROR "${aggregate} did not resolve ${group}")
            endif()
            string(REPLACE "-" "_" member_suffix "${group}")
            btstack_collect_sources(aggregate_sources GROUPS ${aggregate_groups})
            foreach(source IN LISTS btstack_sources_${member_suffix})
                if(NOT "${BTSTACK_ROOT}/${source}" IN_LIST aggregate_sources)
                    message(FATAL_ERROR "${aggregate} did not include ${source}")
                endif()
            endforeach()
        endforeach()
    endforeach()
    btstack_resolve_groups(posix_groups GROUPS platform-posix)
    foreach(group IN ITEMS platform-posix-audio-portaudio platform-posix-audio-sdl2 platform-posix-wav)
        if(NOT group IN_LIST posix_groups)
            message(FATAL_ERROR "platform-posix did not resolve ${group}")
        endif()
    endforeach()
    foreach(aggregate IN ITEMS platform-posix-uart platform-posix)
        btstack_resolve_groups(posix_without_h5 GROUPS ${aggregate})
        btstack_resolve_groups(posix_with_h5 GROUPS ${aggregate} CONFIGURATION_MACROS ENABLE_H5)
        if("slip" IN_LIST posix_without_h5 OR NOT "slip" IN_LIST posix_with_h5)
            message(FATAL_ERROR "Incorrect SLIP dependency for ${aggregate}: ${posix_without_h5} / ${posix_with_h5}")
        endif()
    endforeach()
    btstack_resolve_groups(h5_groups GROUPS hci-transport-h5)
    if(NOT "slip" IN_LIST h5_groups)
        message(FATAL_ERROR "hci-transport-h5 did not resolve slip")
    endif()
    foreach(group IN ITEMS att-db att-db-util att-dispatch gatt-server gatt-client gatt-service-client ble-core)
        if(NOT group IN_LIST ble_all_groups)
            message(FATAL_ERROR "ble-all did not resolve ${group}")
        endif()
    endforeach()
    foreach(source IN ITEMS src/btstack_base64_decoder.c src/btstack_base64_encoder.c)
        if(source IN_LIST btstack_sources_core OR NOT source IN_LIST btstack_sources_base64)
            message(FATAL_ERROR "Incorrect base64 source ownership: ${source}")
        endif()
    endforeach()
    foreach(source IN ITEMS src/l2cap.c src/l2cap_signaling.c)
        if(source IN_LIST btstack_sources_core OR NOT source IN_LIST btstack_sources_l2cap)
            message(FATAL_ERROR "Incorrect L2CAP source ownership: ${source}")
        endif()
    endforeach()
    foreach(group IN ITEMS ble-core classic-rfcomm classic-avdtp-util classic-goep-server)
        btstack_resolve_groups(higher_layer_groups GROUPS ${group})
        if(NOT "l2cap" IN_LIST higher_layer_groups)
            message(FATAL_ERROR "${group} did not resolve l2cap")
        endif()
    endforeach()
    btstack_resolve_example(gap_dedicated_bonding gap_bonding_groups gap_bonding_configurations)
    if(NOT "l2cap" IN_LIST gap_bonding_groups)
        message(FATAL_ERROR "gap_dedicated_bonding did not resolve l2cap")
    endif()
    foreach(group IN ITEMS chunk-buffer fsm hsm linked-queue ltv-builder tlv-builder run-loop-base)
        string(REPLACE "-" "_" suffix "${group}")
        foreach(source IN LISTS btstack_sources_${suffix})
            if(source IN_LIST btstack_sources_core)
                message(FATAL_ERROR "${source} remains in core")
            endif()
        endforeach()
    endforeach()
    set(bcm_downloader chipset/bcm/btstack_chipset_bcm_download_firmware.c)
    btstack_resolve_groups(bcm_groups GROUPS chipset-bcm)
    btstack_collect_sources(bcm_sources GROUPS ${bcm_groups})
    if("${BTSTACK_ROOT}/${bcm_downloader}" IN_LIST bcm_sources)
        message(FATAL_ERROR "BCM driver unexpectedly selects its firmware downloader")
    endif()
    btstack_resolve_groups(bcm_downloader_groups GROUPS chipset-bcm-firmware-downloader)
    btstack_collect_sources(bcm_downloader_sources GROUPS ${bcm_downloader_groups})
    if(NOT chipset-bcm IN_LIST bcm_downloader_groups OR
       NOT "${BTSTACK_ROOT}/${bcm_downloader}" IN_LIST bcm_downloader_sources)
        message(FATAL_ERROR "BCM firmware downloader group is incomplete")
    endif()

    foreach(group IN ITEMS chipset-bcm chipset-realtek chipset-sx128x)
        btstack_resolve_groups(chipset_groups GROUPS ${group})
        if(group STREQUAL "chipset-sx128x")
            set(expected_utility linked-queue)
        else()
            set(expected_utility ltv-builder)
        endif()
        if(NOT expected_utility IN_LIST chipset_groups)
            message(FATAL_ERROR "${group} is missing ${expected_utility}: ${chipset_groups}")
        endif()
    endforeach()
    btstack_resolve_groups(le_audio_groups GROUPS le-audio-core)
    if(NOT base64 IN_LIST le_audio_groups)
        message(FATAL_ERROR "LE Audio did not resolve base64: ${le_audio_groups}")
    endif()

    # Repeated requested groups must not occur in the resolved closure.
    btstack_resolve_groups(resolved GROUPS classic-rfcomm l2cap classic-rfcomm)
    if(NOT "${resolved}" STREQUAL "core;l2cap;classic-rfcomm")
        message(FATAL_ERROR "Resolver did not remove duplicate groups: ${resolved}")
    endif()

    btstack_resolve_example(spp_counter spp_counter_groups spp_counter_configurations)
    if(NOT "${spp_counter_groups}" STREQUAL "classic-sdp-util;core;l2cap;classic-rfcomm;classic-sdp-server;classic-spp-server")
        message(FATAL_ERROR "Unexpected spp_counter source groups: ${spp_counter_groups}")
    endif()
    if(spp_counter_configurations)
        message(FATAL_ERROR
            "Unexpected spp_counter configuration requirements: ${spp_counter_configurations}")
    endif()

    btstack_resolve_example(sdp_general_query sdp_general_query_groups sdp_general_query_configurations)
    if(NOT "${sdp_general_query_groups}" STREQUAL "classic-sdp-util;core;l2cap;classic-sdp-client")
        message(FATAL_ERROR "Unexpected sdp_general_query source groups: ${sdp_general_query_groups}")
    endif()

    btstack_resolve_example(spp_streamer_client spp_streamer_client_groups spp_streamer_client_configurations)
    if(NOT "${spp_streamer_client_groups}" STREQUAL "core;classic-sdp-util;l2cap;classic-sdp-client;classic-rfcomm;classic-sdp-client-rfcomm")
        message(FATAL_ERROR "Unexpected spp_streamer_client source groups: ${spp_streamer_client_groups}")
    endif()

    btstack_resolve_example(spp_and_gatt_counter spp_and_gatt_counter_groups spp_and_gatt_counter_configurations)
    if(NOT "${spp_and_gatt_counter_groups}" STREQUAL "core;l2cap;classic-sdp-util;att-db;att-dispatch;ble-core;classic-rfcomm;classic-sdp-server;gatt-server;classic-spp-server")
        message(FATAL_ERROR "Unexpected spp_and_gatt_counter source groups: ${spp_and_gatt_counter_groups}")
    endif()

    btstack_resolve_example(hid_keyboard_demo hid_keyboard_demo_groups hid_keyboard_demo_configurations)
    if(NOT "${hid_keyboard_demo_groups}" STREQUAL "classic-sdp-util;core;hid-core;classic-device-id-server;ring-buffer;l2cap;classic-sdp-server;hid-parser;classic-hid-device")
        message(FATAL_ERROR "Unexpected hid_keyboard_demo source groups: ${hid_keyboard_demo_groups}")
    endif()

    btstack_resolve_example(hid_host_demo hid_host_demo_groups hid_host_demo_configurations)
    if(NOT "${hid_host_demo_groups}" STREQUAL "core;hid-core;classic-sdp-util;hid-parser;l2cap;classic-sdp-client;classic-hid-host")
        message(FATAL_ERROR "Unexpected hid_host_demo source groups: ${hid_host_demo_groups}")
    endif()

    btstack_resolve_example(gatt_counter gatt_counter_groups gatt_counter_configurations)
    if(NOT "${gatt_counter_groups}" STREQUAL "core;l2cap;att-db;att-dispatch;ble-core;gatt-server")
        message(FATAL_ERROR "Unexpected gatt_counter source groups: ${gatt_counter_groups}")
    endif()
    if(NOT "${gatt_counter_configurations}" STREQUAL "ENABLE_LE_PERIPHERAL")
        message(FATAL_ERROR
            "Unexpected gatt_counter configuration requirements: ${gatt_counter_configurations}")
    endif()

    btstack_resolve_example_for_port(test-audio le_audio_broadcast_sink_lite
        le_audio_groups le_audio_configurations)
    if(NOT "${le_audio_configurations}" STREQUAL
            "ENABLE_LE_ISOCHRONOUS_STREAMS;ENABLE_LE_PERIODIC_ADVERTISING")
        message(FATAL_ERROR
            "Unexpected LE Audio configuration requirements: ${le_audio_configurations}")
    endif()

    btstack_resolve_groups(gatt_service_client_groups GROUPS gatt-service-client)
    if(NOT "${gatt_service_client_groups}" STREQUAL "core;l2cap;att-dispatch;ble-core;gatt-client;gatt-service-client")
        message(FATAL_ERROR
            "Unexpected gatt-service-client source groups: ${gatt_service_client_groups}")
    endif()
    if("src/ble/gatt_service_client.c" IN_LIST btstack_sources_gatt_service_clients)
        message(FATAL_ERROR "gatt-service-clients includes the shared client helper")
    endif()
    if("src/ble/gatt_service_client.c" IN_LIST btstack_sources_gatt_services)
        message(FATAL_ERROR "gatt-services includes the shared client helper")
    endif()

    btstack_resolve_example(gatt_battery_query gatt_battery_query_groups gatt_battery_query_configurations)
    if(NOT "${gatt_battery_query_groups}" STREQUAL "core;l2cap;att-db;att-dispatch;ble-core;gatt-client;gatt-server;gatt-service-battery-service-client")
        message(FATAL_ERROR
            "Unexpected gatt_battery_query source groups: ${gatt_battery_query_groups}")
    endif()
    if(gatt_battery_query_configurations)
        message(FATAL_ERROR
            "Unexpected gatt_battery_query configuration requirements: ${gatt_battery_query_configurations}")
    endif()

    btstack_resolve_example(hog_host_demo hog_host_demo_groups hog_host_demo_configurations)
    if(NOT "${hog_host_demo_groups}" STREQUAL "core;hid-core;l2cap;hid-parser;att-db;att-dispatch;ble-core;gatt-client;gatt-server;gatt-service-client;gatt-service-hids-host")
        message(FATAL_ERROR
            "Unexpected hog_host_demo source groups: ${hog_host_demo_groups}")
    endif()
    if(hog_host_demo_configurations)
        message(FATAL_ERROR
            "Unexpected hog_host_demo configuration requirements: ${hog_host_demo_configurations}")
    endif()

    set(gatt_service_client_leaves
        gatt-service-hids-host
        gatt-service-immediate-alert-service-client
        gatt-service-link-loss-service-client
        gatt-service-object-transfer-service-client
        gatt-service-scan-parameters-service-client
        gatt-service-tx-power-service-client
    )
    set(gatt_client_leaves
        gatt-service-ancs-client
        gatt-service-battery-service-client
        gatt-service-device-information-service-client
    )
    set(gatt_server_leaves
        gatt-service-battery-service-server
        gatt-service-battery-service-v1-server
        gatt-service-bond-management-service-server
        gatt-service-cycling-power-service-server
        gatt-service-cycling-speed-and-cadence-service-server
        gatt-service-device-information-service-server
        gatt-service-heart-rate-service-server
        gatt-service-hids-device
        gatt-service-immediate-alert-service-server
        gatt-service-link-loss-service-server
        gatt-service-nordic-spp-service-server
        gatt-service-object-transfer-service-server
        gatt-service-scan-parameters-service-server
        gatt-service-tx-power-service-server
        gatt-service-ublox-spp-service-server
    )
    btstack_resolve_groups(all_service_clients GROUPS gatt-service-clients)
    btstack_resolve_groups(all_service_servers GROUPS gatt-service-servers)
    btstack_resolve_groups(all_services GROUPS gatt-services)
    foreach(aggregate IN ITEMS gatt_service_clients gatt_service_servers gatt_services)
        if(btstack_sources_${aggregate})
            message(FATAL_ERROR "${aggregate} must not own sources")
        endif()
    endforeach()
    foreach(group IN LISTS gatt_service_client_leaves gatt_client_leaves)
        if(NOT group IN_LIST all_service_clients OR NOT group IN_LIST all_services OR
           group IN_LIST all_service_servers)
            message(FATAL_ERROR "Incorrect aggregate membership for ${group}")
        endif()
    endforeach()
    foreach(group IN LISTS gatt_server_leaves)
        if(NOT group IN_LIST all_service_servers OR NOT group IN_LIST all_services OR
           group IN_LIST all_service_clients)
            message(FATAL_ERROR "Incorrect aggregate membership for ${group}")
        endif()
    endforeach()
    foreach(group IN ITEMS gatt-client gatt-service-client ble-core hid-parser)
        if(NOT group IN_LIST all_services)
            message(FATAL_ERROR "gatt-services did not resolve ${group}")
        endif()
    endforeach()
    foreach(group IN LISTS gatt_service_client_leaves)
        btstack_resolve_groups(resolved GROUPS ${group})
        list(FIND resolved gatt-service-client dependency_index)
        if(dependency_index EQUAL -1)
            message(FATAL_ERROR "${group} did not resolve gatt-service-client")
        endif()
    endforeach()
    foreach(group IN LISTS gatt_client_leaves)
        btstack_resolve_groups(resolved GROUPS ${group})
        list(FIND resolved gatt-client dependency_index)
        if(dependency_index EQUAL -1)
            message(FATAL_ERROR "${group} did not resolve gatt-client")
        endif()
    endforeach()
    foreach(group IN LISTS gatt_server_leaves)
        btstack_resolve_groups(resolved GROUPS ${group})
        list(FIND resolved gatt-server dependency_index)
        if(dependency_index EQUAL -1)
            message(FATAL_ERROR "${group} did not resolve gatt-server")
        endif()
    endforeach()

    btstack_resolve_groups(classic_all_groups GROUPS classic-all)
    if(btstack_sources_classic_all)
        message(FATAL_ERROR "classic-all must not own sources")
    endif()
    foreach(group IN LISTS btstack_source_groups)
        if(group MATCHES "^classic-" AND NOT group IN_LIST classic_all_groups)
            message(FATAL_ERROR "classic-all did not resolve ${group}")
        endif()
    endforeach()
    foreach(group IN ITEMS classic-bnep third-party-bluedroid-sbc third-party-md5)
        if(NOT group IN_LIST classic_all_groups)
            message(FATAL_ERROR "classic-all did not resolve ${group}")
        endif()
    endforeach()
    foreach(group IN ITEMS link-key-db-memory link-key-db-static link-key-db-tlv bnep-lwip)
        if(group IN_LIST classic_all_groups)
            message(FATAL_ERROR "classic-all unexpectedly resolved ${group}")
        endif()
    endforeach()

    btstack_resolve_example_for_port(test-audio a2dp_source_demo
        a2dp_source_groups a2dp_source_configurations)
    foreach(group IN ITEMS classic-a2dp-source classic-btstack-sbc third-party-bluedroid-sbc)
        list(FIND a2dp_source_groups ${group} group_index)
        if(group_index EQUAL -1)
            message(FATAL_ERROR "a2dp_source_demo did not resolve ${group}")
        endif()
    endforeach()
    if(a2dp_source_configurations)
        message(FATAL_ERROR
            "Unexpected a2dp_source_demo configuration requirements: ${a2dp_source_configurations}")
    endif()

    btstack_resolve_example_for_port(test-audio a2dp_sink_demo
        a2dp_sink_groups a2dp_sink_configurations)
    foreach(group IN ITEMS classic-btstack-sbc-bluedroid classic-btstack-sbc-plc
            third-party-bluedroid-sbc-decoder third-party-bluedroid-sbc-encoder)
        list(FIND a2dp_sink_groups ${group} group_index)
        if(group_index EQUAL -1)
            message(FATAL_ERROR "a2dp_sink_demo did not resolve ${group}")
        endif()
    endforeach()
    foreach(group IN ITEMS classic-btstack-sbc classic-btstack-sbc-decoder-bluedroid
            classic-btstack-sbc-encoder-bluedroid third-party-bluedroid-sbc)
        if(group IN_LIST a2dp_sink_groups)
            message(FATAL_ERROR "a2dp_sink_demo unexpectedly resolved ${group}")
        endif()
    endforeach()
    foreach(group IN ITEMS classic_btstack_sbc third_party_bluedroid_sbc)
        if(btstack_sources_${group})
            message(FATAL_ERROR "${group} must not own sources")
        endif()
    endforeach()

    expect_failure(unknown "Unknown BTstack source group 'missing-group'")
    expect_failure(cycle "Cyclic BTstack source-group dependencies")
    foreach(mode IN ITEMS no_port_filter no_port_capability no_port_configuration no_port_library)
        expect_failure(${mode} "No BTstack port is defined")
    endforeach()
    expect_failure(no_port_baseline "BTstack port 'test-port' has no baseline")
    expect_failure(unknown_port "BTstack port 'missing-port' has not been declared")
endif()
