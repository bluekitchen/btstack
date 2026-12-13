#!/usr/bin/env python3
"""Build a standalone consumer and check missing-feature diagnostics."""

import os
import json
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
STANDALONE = ROOT / "port" / "posix-h4" / "gatt-counter-standalone"


class ExternalProjectTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix="btstack-external-test-")
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.env = os.environ.copy()
        # Keep compiler cache files out of a user's home directory in CI.
        self.env["CCACHE_DISABLE"] = "1"

    def cmake(self, *args):
        return subprocess.run(["cmake", *map(str, args)], cwd=self.directory,
                              env=self.env, text=True, capture_output=True)

    def test_posix_uart_h5_config_selects_slip(self):
        source = self.directory / "posix-uart"
        source.mkdir()
        (source / "btstack_config.h").write_text(
            '#ifdef TEST_H5\n#define ENABLE_H5\n#endif\n', encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\nproject(posix_uart C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'if(WITH_H5)\n  set(defs TEST_H5)\nendif()\n'
            'btstack_add_library(btstack CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" '
            'GROUPS platform-posix-uart CONFIG_DEFINITIONS ${defs})\n'
            'get_target_property(sources btstack SOURCES)\n'
            'string(JOIN ";" sources_text ${sources})\n'
            'if(WITH_H5 AND NOT sources_text MATCHES "btstack_slip.c")\n'
            '  message(FATAL_ERROR "SLIP source missing")\n'
            'elseif(NOT WITH_H5 AND sources_text MATCHES "btstack_slip.c")\n'
            '  message(FATAL_ERROR "Unexpected SLIP source")\nendif()\n', encoding="utf-8")
        for enabled in (False, True):
            result = self.cmake("-S", source, "-B", self.directory / ("h5-on" if enabled else "h5-off"),
                                f"-DBTSTACK_MODULE={ROOT / 'tool/cmake/BTstack.cmake'}",
                                f"-DWITH_H5={'ON' if enabled else 'OFF'}")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_modplayer_conditional_dependency(self):
        source = self.directory / "modplayer"
        source.mkdir()
        (source / "btstack_config.h").write_text(
            (ROOT / "port/libusb/btstack_config.h").read_text(encoding="utf-8").replace(
                "#define ENABLE_MODPLAYER", "#ifdef TEST_MODPLAYER\n#define ENABLE_MODPLAYER\n#endif"),
            encoding="utf-8")
        (source / "main.c").write_text("int main(void) { return 0; }\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\n'
            'project(modplayer C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'if(WITH_MOD)\n  set(defs TEST_MODPLAYER)\n  add_compile_definitions(TEST_MODPLAYER)\nendif()\n'
            'btstack_add_library(standalone CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" '
            'GROUPS audio-player CONFIG_DEFINITIONS ${defs})\n'
            'get_target_property(sources standalone SOURCES)\n'
            'string(JOIN ";" sources_text ${sources})\n'
            'if(WITH_MOD AND NOT sources_text MATCHES "hxcmod.c")\n'
            '  message(FATAL_ERROR "MOD source missing")\n'
            'elseif(NOT WITH_MOD AND sources_text MATCHES "hxcmod.c")\n'
            '  message(FATAL_ERROR "Unexpected MOD source")\nendif()\n'
            'btstack_declare_port(test-port)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" DEFINITIONS ${defs})\n'
            'btstack_set_port_baseline(GROUPS core PUBLIC_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")\n'
            'btstack_declare_application(test SOURCES main.c NEEDS audio-player)\n'
            'btstack_add_application_library(TARGET scoped APPLICATION test)\n'
            'get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)\n'
            'string(JOIN ";" targets_text ${targets})\n'
            'if(WITH_MOD AND NOT targets_text MATCHES "group_third_party_hxcmod_")\n'
            '  message(FATAL_ERROR "Scoped MOD target missing")\n'
            'elseif(NOT WITH_MOD AND targets_text MATCHES "group_third_party_hxcmod_")\n'
            '  message(FATAL_ERROR "Unexpected scoped MOD target")\nendif()\n'
            'btstack_add_application_executable(test APPLICATION test)\n'
            'target_link_libraries(test PRIVATE scoped)\n', encoding="utf-8")
        for enabled in (False, True):
            build = self.directory / ("mod-on" if enabled else "mod-off")
            result = self.cmake("-S", source, "-B", build,
                                f"-DBTSTACK_MODULE={ROOT / 'tool/cmake/BTstack.cmake'}",
                                f"-DWITH_MOD={'ON' if enabled else 'OFF'}")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            result = self.cmake("--build", build, "--parallel", "2")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_rtt_bundled_and_pico_sdk_core(self):
        compiler = shutil.which("arm-none-eabi-gcc")
        linker = shutil.which("arm-none-eabi-ld")
        nm = shutil.which("arm-none-eabi-nm")
        sdk = Path(os.environ.get("PICO_SDK_PATH", ROOT.parent / "pico" / "pico-sdk"))
        sdk_rtt = sdk / "src/rp2_common/pico_stdio_rtt/SEGGER"
        if not compiler or not linker or not nm or not (sdk_rtt / "RTT/SEGGER_RTT.c").is_file():
            self.skipTest("Pico SDK RTT sources and ARM toolchain are required")

        bundled = ROOT / "3rd-party/segger-rtt"
        (self.directory / "btstack_config.h").write_text("#define ENABLE_SEGGER_RTT\n", encoding="utf-8")
        (self.directory / "main.c").write_text(
            '#include "SEGGER_RTT.h"\nint main(void) { return SEGGER_RTT_printf(0, "%d", 42); }\n',
            encoding="utf-8")
        for name, core, includes, use_syscalls in (
            ("bundled", bundled / "SEGGER_RTT.c", [bundled], True),
            ("pico", sdk_rtt / "RTT/SEGGER_RTT.c", [sdk_rtt / "RTT", sdk_rtt / "Config"], False),
        ):
            with self.subTest(provider=name):
                build = self.directory / name
                build.mkdir()
                sources = [core, bundled / "SEGGER_RTT_printf.c", self.directory / "main.c"]
                if use_syscalls:
                    sources.append(bundled / "SEGGER_RTT_Syscalls_GCC.c")
                objects = []
                for index, source in enumerate(sources):
                    obj = build / f"{index}.o"
                    command = [compiler, "-mcpu=cortex-m0plus", "-mthumb", "-c", str(source), "-o", str(obj),
                               "-I", str(self.directory)]
                    for directory in includes:
                        command.extend(["-I", str(directory)])
                    result = subprocess.run(command, text=True, capture_output=True, env=self.env)
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    objects.append(obj)
                combined = build / "rtt.o"
                result = subprocess.run([linker, "-r", "-o", str(combined), *map(str, objects)],
                                        text=True, capture_output=True, env=self.env)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                result = subprocess.run([nm, "-g", str(combined)], text=True, capture_output=True, env=self.env)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                symbols = [line.split() for line in result.stdout.splitlines()]
                for symbol in ("_SEGGER_RTT", "SEGGER_RTT_Write", "SEGGER_RTT_printf"):
                    self.assertEqual(sum(parts[-1] == symbol and parts[-2] != "U" for parts in symbols), 1)
                    self.assertFalse(any(parts[-1] == symbol and parts[-2] == "U" for parts in symbols))
                self.assertEqual(sum(parts[-1] == "_write" and parts[-2] != "U" for parts in symbols),
                                 int(use_syscalls))

    @unittest.skipIf(os.name == "nt", "the standalone example requires POSIX")
    def test_standalone_project_build(self):
        build = self.directory / "build"
        result = self.cmake("-S", STANDALONE, "-B", build)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = self.cmake("--build", build, "--parallel", "2")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue((build / "btstack-gatt" / "gatt_counter" / "gatt_counter.h").is_file())
        self.assertTrue((build / "gatt_counter").is_file())
        self.env.pop("LIBRARY", None)
        result = self.cmake("--build", build, "--target", "library-info")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for expected in ("standalone_btstack", "Resolved groups:", "gatt-server",
                         "ENABLE_BLE", "src/ble/att_server.c", "platform/posix"):
            self.assertIn(expected, result.stdout + result.stderr)

    def test_select_library_and_later_target_changes(self):
        source = self.directory / "multiple-libraries"
        source.mkdir()
        (source / "btstack_config.h").write_text("#define ENABLE_BLE\n", encoding="utf-8")
        (source / "extra.c").write_text("void extra(void) {}\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\n'
            'project(multiple_libraries C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'btstack_add_library(first CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" GROUPS core)\n'
            'btstack_add_library(second CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" GROUPS gatt-server)\n'
            'target_sources(second PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/extra.c")\n'
            'target_include_directories(second PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/extra-includes")\n',
            encoding="utf-8")
        build = self.directory / "multiple-build"
        result = self.cmake("-S", source, "-B", build,
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.env.pop("LIBRARY", None)
        result = self.cmake("--build", build, "--target", "library-info")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Set LIBRARY", result.stdout + result.stderr)
        self.env["LIBRARY"] = "second"
        result = self.cmake("--build", build, "--target", "library-info")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for expected in ("BTstack library: second", "extra.c", "extra-includes", "ENABLE_BLE"):
            self.assertIn(expected, result.stdout + result.stderr)
        self.env["LIBRARY"] = "unknown"
        result = self.cmake("--build", build, "--target", "library-info")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Unknown BTstack library", result.stdout + result.stderr)

    def test_missing_required_feature(self):
        source = self.directory / "missing-feature"
        source.mkdir()
        (source / "btstack_config.h").write_text("#pragma once\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\n'
            'project(missing_feature C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'btstack_add_library(test_btstack CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" '
            'GROUPS gatt-server)\n', encoding="utf-8")
        result = self.cmake("-S", source, "-B", self.directory / "missing-build",
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}")
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ENABLE_BLE", result.stdout + result.stderr)
        self.assertIn("required by the selected groups", result.stdout + result.stderr)

    def test_port_and_application_helpers(self):
        source = self.directory / "port-helpers"
        source.mkdir()
        (source / "btstack_config.h").write_text(
            "#ifdef PROJECT_BLE\n#define ENABLE_BLE\n#endif\n", encoding="utf-8")
        (source / "main.c").write_text(
            "int extra(void); int main(void) { return extra(); }\n", encoding="utf-8")
        (source / "extra.c").write_text("int extra(void) { return 0; }\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\n'
            'project(port_helpers C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'btstack_declare_port(test-port)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h" '
            'DEFINITIONS PROJECT_BLE OUTPUT macros)\n'
            'if(NOT "ENABLE_BLE" IN_LIST macros OR NOT "ENABLE_BLE" IN_LIST btstack_port_test_port_configuration_macros)\n'
            '  message(FATAL_ERROR "Port configuration was not registered in the caller")\n'
            'endif()\n'
            'btstack_set_port_baseline(GROUPS core)\n'
            'btstack_declare_application(with_gatt SOURCES main.c GATT_DB "${BTSTACK_GATT}" NEEDS core)\n'
            'btstack_declare_application(without_gatt SOURCES main.c NEEDS core)\n'
            'btstack_add_application_library(TARGET test_library APPLICATION with_gatt)\n'
            'get_target_property(includes test_library INTERFACE_INCLUDE_DIRECTORIES)\n'
            'if(NOT "${BTSTACK_ROOT}/src" IN_LIST includes)\n'
            '  message(FATAL_ERROR "Standard public includes were not propagated: ${includes}")\n'
            'endif()\n'
            'btstack_add_application_executable(with_gatt APPLICATION with_gatt SOURCES extra.c)\n'
            'btstack_add_application_executable(without_gatt APPLICATION without_gatt SOURCES extra.c)\n',
            encoding="utf-8")
        build = self.directory / "port-helpers-build"
        result = self.cmake("-S", source, "-B", build,
                            f"-DBTSTACK_ROOT={ROOT}",
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}",
                            f"-DBTSTACK_GATT={ROOT / 'example' / 'gatt_counter.gatt'}")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = self.cmake("--build", build, "--target", "with_gatt", "without_gatt", "--parallel", "2")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue((build / "btstack-gatt" / "with_gatt" / "gatt_counter.h").is_file())

    def test_capability_definitions_and_shared_groups(self):
        source = self.directory / "capabilities"
        source.mkdir()
        (source / "btstack_config.h").write_text((STANDALONE / "btstack_config.h").read_text(), encoding="utf-8")
        (source / "audio-include").mkdir()
        (source / "audio-include" / "audio_test.h").write_text("int audio_test(void);\n", encoding="utf-8")
        (source / "audio.c").write_text("int audio_test(void) { return 0; }\n", encoding="utf-8")
        (source / "port.c").write_text(
            "#ifdef EXPECT_AUDIO\n#include <audio_test.h>\n#ifndef HAVE_TEST_AUDIO\n#error missing capability\n#endif\n"
            "#else\n#ifdef HAVE_TEST_AUDIO\n#error leaked capability\n#endif\n#endif\n"
            "int port_function(void) {\n#ifdef EXPECT_AUDIO\n return audio_test();\n#else\n return 0;\n#endif\n}\n", encoding="utf-8")
        (source / "main.c").write_text("int port_function(void); int main(void) { return port_function(); }\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\nproject(capabilities C)\n'
            'set(CMAKE_EXPORT_COMPILE_COMMANDS ON)\ninclude("${BTSTACK_MODULE}")\n'
            'btstack_declare_port(test)\n'
            'add_library(audio_dependency STATIC audio.c)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h")\n'
            'btstack_declare_port_capability(CAPABILITY audio GROUPS core DEFINES HAVE_TEST_AUDIO EXPECT_AUDIO '
            'INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/audio-include" LINK_LIBRARIES audio_dependency)\n'
            'btstack_declare_application(audio_app SOURCES main.c NEEDS core audio)\n'
            'btstack_declare_application(plain_app SOURCES main.c NEEDS core)\n'
            'btstack_filter_applications_for_port(selected CANDIDATES audio_app plain_app)\n'
            'btstack_add_scoped_group_object_library(OUTPUT_TARGET obj_a TARGET_PREFIX check GROUP core CAPABILITY_INCLUDE_DIRECTORIES /one)\n'
            'btstack_add_scoped_group_object_library(OUTPUT_TARGET obj_b TARGET_PREFIX check GROUP core CAPABILITY_INCLUDE_DIRECTORIES /two)\n'
            'if(obj_a STREQUAL obj_b)\n message(FATAL_ERROR "Include paths must distinguish group targets")\nendif()\n'
            'set_target_properties(${obj_a} ${obj_b} PROPERTIES EXCLUDE_FROM_ALL TRUE)\n'
            'btstack_set_port_baseline(GROUPS core SOURCES port.c PUBLIC_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")\n'
            'foreach(app IN LISTS selected)\n'
            '  btstack_add_application_library(TARGET lib_${app} APPLICATION ${app})\n'
            '  btstack_add_application_executable(${app} APPLICATION ${app})\n'
            '  target_link_libraries(${app} PRIVATE lib_${app})\nendforeach()\n'
            'btstack_add_info_targets()\n'
            'get_target_property(plain_links lib_plain_app INTERFACE_LINK_LIBRARIES)\n'
            'if(plain_links MATCHES "audio_dependency")\n message(FATAL_ERROR "Audio dependency leaked to plain app")\nendif()\n', encoding="utf-8")
        build = self.directory / "capabilities-build"
        result = self.cmake("-S", source, "-B", build,
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = self.cmake("--build", build, "--parallel", "2")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.env["APPLICATION"] = "audio_app"
        result = self.cmake("--build", build, "--target", "application-sources")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        audio_manifest = build / "audio_app-application_sources.json"
        manifest = json.loads(audio_manifest.read_text())
        self.assertEqual(manifest["schema_version"], 1)
        self.assertEqual((manifest["port"], manifest["application"]), ("test", "audio_app"))
        self.assertIn(str(source / "port.c"), manifest["sources"])
        self.assertIn(str(source / "audio-include"), manifest["include_directories"])
        result = subprocess.run([sys.executable, str(ROOT / "tool/generate_sbom.py"), "--sources",
                                 str(audio_manifest)],
                                text=True, capture_output=True, env=self.env)
        self.assertEqual(result.returncode, 0, result.stderr)
        bom = json.loads(result.stdout)
        self.assertIn({"name": "btstack:build:application", "value": "audio_app"},
                      bom["metadata"]["properties"])
        self.env["APPLICATION"] = "plain_app"
        result = self.cmake("--build", build, "--target", "application-sources")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(json.loads((build / "plain_app-application_sources.json").read_text())["application"],
                         "plain_app")
        self.assertEqual(json.loads(audio_manifest.read_text())["application"], "audio_app")
        self.env["APPLICATION"] = "unknown"
        result = self.cmake("--build", build, "--target", "application-sources")
        self.assertNotEqual(result.returncode, 0)
        commands = json.loads((build / "compile_commands.json").read_text())
        core = [x["command"] for x in commands if x["file"].endswith("/src/btstack_memory.c")
                and "check_group_core" not in x["command"]
                and "CMakeFiles/btstack.dir/" not in x["command"]]
        self.assertEqual(len(core), 2)
        self.assertEqual(sum("HAVE_TEST_AUDIO" in command for command in core), 1)
        self.assertEqual(sum("audio-include" in command for command in core), 1)
        mains = [x["command"] for x in commands if x["file"].endswith("/main.c")]
        self.assertEqual(sum("HAVE_TEST_AUDIO" in command for command in mains), 1)

    def test_manifest_component_associations(self):
        source = self.directory / "component-associations"
        source.mkdir()
        (source / "btstack_config.h").write_text("#define ENABLE_CLASSIC\n#define ENABLE_BLE\n", encoding="utf-8")
        (source / "main.c").write_text("int main(void) { return 0; }\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\nproject(component_associations C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'btstack_declare_port(test)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h")\n'
            'btstack_declare_port_capability(CAPABILITY leds SOURCES main.c COMPONENTS 3rd-party/tinydir)\n'
            'btstack_declare_application(plain SOURCES main.c NEEDS core leds COMPONENTS 3rd-party/qr-code-generator)\n'
            'btstack_declare_application(audio SOURCES main.c NEEDS classic-a2dp-sink)\n'
            'btstack_filter_applications_for_port(selected CANDIDATES plain audio)\n'
            'btstack_set_port_baseline(GROUPS core PUBLIC_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}" COMPONENTS 3rd-party/md5)\n'
            'foreach(app IN LISTS selected)\n'
            '  btstack_add_application_library(TARGET lib_${app} APPLICATION ${app})\n'
            'endforeach()\n'
            'btstack_add_info_targets()\n', encoding="utf-8")
        build = self.directory / "component-associations-build"
        result = self.cmake("-S", source, "-B", build,
                            f"-DBTSTACK_MODULE={ROOT / 'tool/cmake/BTstack.cmake'}")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for app, expected_codec in (("plain", False), ("audio", True)):
            self.env["APPLICATION"] = app
            result = self.cmake("--build", build, "--target", "application-sources")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            path = build / f"{app}-application_sources.json"
            manifest = json.loads(path.read_text())
            self.assertIn("core", manifest["groups"])
            if app == "plain":
                self.assertIn("3rd-party/tinydir", manifest["components"])
                self.assertIn("3rd-party/qr-code-generator", manifest["components"])
                self.assertIn("3rd-party/md5", manifest["components"])
                self.assertIn(str(ROOT / "3rd-party/bluedroid/encoder/include"), manifest["include_directories"])
            result = subprocess.run([sys.executable, str(ROOT / "tool/generate_sbom.py"), "--sources", str(path)],
                                    text=True, capture_output=True, env=self.env)
            self.assertEqual(result.returncode, 0, result.stderr)
            names = {item["name"] for item in json.loads(result.stdout)["components"]}
            self.assertEqual("Android SBC Encoder" in names, expected_codec)
            self.assertEqual("Android SBC Decoder" in names, expected_codec)
            if app == "plain":
                self.assertIn("tinydir", names)
                self.assertNotIn("Google LC3 Codec", names)

    def test_transitive_lwip_provider_build(self):
        source = self.directory / "lwip-provider"
        source.mkdir()
        (source / "btstack_config.h").write_text(
            (ROOT / "port" / "libusb" / "btstack_config.h").read_text(), encoding="utf-8")
        (source / "main.c").write_text('#include "bnep_lwip.h"\nint main(void) { return 0; }\n', encoding="utf-8")
        (source / "port.c").write_text('void test_port(void) {}\n', encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\nproject(lwip_provider C)\n'
            'include("${BTSTACK_MODULE}")\n'
            'btstack_declare_port(test)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h")\n'
            'btstack_declare_port_capability(CAPABILITY lwip GROUPS third-party-lwip lwip-platform PUBLIC_INCLUDE_DIRECTORIES '
            '"${BTSTACK_ROOT}/3rd-party/lwip/core/src/include" "${BTSTACK_ROOT}/platform/lwip/port")\n'
            'btstack_declare_application(app SOURCES main.c NEEDS bnep-lwip)\n'
            'btstack_set_port_baseline(GROUPS core SOURCES port.c PUBLIC_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")\n'
            'btstack_add_application_library(TARGET app_lib APPLICATION app)\n'
            'btstack_add_application_executable(app APPLICATION app)\n'
            'target_link_libraries(app PRIVATE app_lib)\n', encoding="utf-8")
        build = self.directory / "lwip-provider-build"
        result = self.cmake("-S", source, "-B", build,
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}",
                            f"-DBTSTACK_ROOT={ROOT}")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = self.cmake("--build", build, "--target", "app_lib", "--parallel", "2")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_capability_cannot_change_selection(self):
        source = self.directory / "circular"
        source.mkdir()
        (source / "btstack_config.h").write_text(
            "#ifdef USE_AUDIO\n#define ENABLE_BLE\n#endif\n", encoding="utf-8")
        (source / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.18)\nproject(circular C)\n'
            'include("${BTSTACK_MODULE}")\nbtstack_declare_port(test)\n'
            'btstack_configure_port(CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h")\n'
            'btstack_declare_port_capability(CAPABILITY audio GROUPS core DEFINES USE_AUDIO)\n'
            'btstack_declare_application(app SOURCES main.c NEEDS audio)\n'
            'btstack_filter_applications_for_port(selected CANDIDATES app)\n', encoding="utf-8")
        result = self.cmake("-S", source, "-B", self.directory / "circular-build",
                            f"-DBTSTACK_MODULE={ROOT / 'tool' / 'cmake' / 'BTstack.cmake'}")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("change selection macro 'ENABLE_BLE'", result.stdout + result.stderr)


if __name__ == "__main__":
    unittest.main()
