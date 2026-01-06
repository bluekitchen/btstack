cmake_minimum_required (VERSION 3.5)
project(gatt-client-test)

# pkgconfig
find_package(PkgConfig REQUIRED)

# CppuTest
pkg_check_modules(CPPUTEST REQUIRED cpputest)
include_directories(${CPPUTEST_INCLUDE_DIRS})
link_directories(${CPPUTEST_LIBRARY_DIRS})
link_libraries(${CPPUTEST_LIBRARIES})

include_directories(../include/coverage-ble)
include_directories(../../src)
include_directories(../../3rd-party/rijndael/)
include_directories(../../3rd-party/micro-ecc/)
include_directories( ${CMAKE_CURRENT_BINARY_DIR})

set(SOURCES
	../../src/ad_parser.c
	../../src/ble/att_db.c
	../../src/ble/att_dispatch.c
	../../src/ble/gatt_client.c
	../../src/ble/gatt_service_client.c
	../../src/ble/le_device_db_memory.c
	../../src/btstack_linked_list.c
	../../src/btstack_memory.c
	../../src/btstack_memory_pool.c
	../../src/btstack_util.c
	../../src/hci_cmd.c
	../../src/hci_dump.c
	../../src/hci_event_builder.c
	../../src/btstack_crypto.c
	../../src/le-audio/gatt-service/coordinated_set_identification_service_client.c
	../../3rd-party/rijndael/rijndael.c
	../../3rd-party/micro-ecc/uECC.c
)

add_compile_definitions(HAVE_ASSERT)

# create static lib
add_library(btstack STATIC ${SOURCES})

# create targets
foreach(EXAMPLE_FILE gatt_client_crypto_test.cpp)
	get_filename_component(EXAMPLE ${EXAMPLE_FILE} NAME_WE)
	set (SOURCE_FILES ${EXAMPLE_FILE} mock.c)
	add_executable(${EXAMPLE} ${SOURCE_FILES} )
	target_link_libraries(${EXAMPLE} btstack)
endforeach(EXAMPLE_FILE)
