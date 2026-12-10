Before the introduction of BTstack’s CMake integration helpers, you had to manually maintain BTstack source-file and include-directory lists by hand. Now, you can use the integration helpers - only referred to as 'helpers' in the following - to add only the BTstack code that your Bluetooth application needs. They support two workflows:

- integration workflow: add BTstack to an existing CMake project that already owns its application target; or
- port workflow: author a new BTstack port that builds one or more applications for a board.

The helpers do not define a top-level project or choose a toolchain, SDK, board, or Bluetooth controller. Those decisions remain with your project or port.

## Concepts

The following terms have cyclic dependencies in their explanation, so we start with a quick overview before we introduce them in detail:

![cmake_concepts](picts/cmake.png)

| Term | Meaning |
| --- | --- |
| Configuration macro | A C preprocessor macro, normally `HAVE_*` or `ENABLE_*`, that describes a platform property or an enabled BTstack feature. |
| Source group | A named collection of related BTstack source files. A source group can depend hierarchically on other source groups.|
| Catalog | CMake data that stores source groups, their source files, dependencies, and include directories. |
| Application | A named Bluetooth program, with its own source files and optional GATT database, that declares what it needs. BTstack's built-in examples are applications. An application is independent of a port.|
| Needs | The application property that lists required source groups, configuration macros, and capabilities. |
| Resolver | The CMake logic that expands an application's requested needs into a resolved group set and verifies its macro and capability requirements. |
| Port | The board- and platform-specific CMake setup. It defines the common baseline, configuration, and optional services used to build supported applications. |
| Baseline | The source groups and port-local sources that a port supplies to every application it builds. |
| Capability | An optional service that a port offers to applications, together with the build inputs that implement it. |


### Source groups

Let's consider an application that wants to provide a GATT server. For this you need to add the server implementation and its lower protocol layers. Bluetooth profiles and shared infrastructure recur often enough that maintaining their individual file lists would be impractical. A source group is BTstack's name for such a collection of related source files. It allows to request the `gatt-server` group, rather than its individual files.

Most source group names correspond to a Bluetooth protocol or profile, such as `gatt-server` or `classic-rfcomm`. Others describe infrastructure, such as `hci-transport-h4`, `platform-posix-run-loop`, chipset support, or third-party C code. Group names use lowercase hyphenated words. Source groups can depend hierarchically on other source groups; the resolver manages those dependencies.

The catalog in `tool/cmake/BTstackSources.cmake` lists the source files, as well as private and public include directories associated with each group. It also contains BTstack's common public include directories. BlueKitchen maintains the catalog with `tool/create_cmake_sources.py`.

Private include directories are used to compile the files in the source groups itself. Public include directories contain headers needed by higher-layer source groups and the application. Source groups, ports, and capabilities can each contribute public include directories when they are selected.

Groups are reusable BTstack components, not complete board configurations. A custom project or port still has to choose its run loop, HCI transport, storage backend, chipset support, SDK integration, and board-specific files.

To browse the catalog from the BTstack repository root:

```sh
python3 tool/btstack_groups.py list
python3 tool/btstack_groups.py list --filter run-loop
python3 tool/btstack_groups.py list --markdown
python3 tool/btstack_groups.py info gatt-server
```

`list --markdown` prints a table of groups and their descriptions; it can also be combined with `--filter`. `info` shows a source group's direct dependencies, resolved source group set, required configuration macros, source files, and public include directories. Both source and include paths are relative to the BTstack root. Some direct dependencies are internal configuration markers, so they are not selectable groups and do not appear in the resolved source closure. Run `python3 tool/btstack_groups.py --help` for all commands and options. The wrapper requires CMake on `PATH`, but can run from any directory.

### Configuration macros in `btstack_config.h`

BTstack is configured by the C set of preprocessor macros visible during compilation. `btstack_config.h` defines most of them, although the build can also provide additional compiler definitions. This header file is owned by the port; the helpers do not generate or modify it.

The macros fall into three broad categories:

- `HAVE_*` describes services supplied by the platform, such as dynamic memory or an audio HAL.
- `ENABLE_*` selects BTstack protocols and features, such as Classic Bluetooth, BLE, or Cross-Transport Key-Derivation.
- Other macros set buffer sizes, structure limits, and implementation options such as static-memory and persistent-storage configuration.

For the complete list and their C-level meaning, see the [general configuration reference](how_to.md#sec:btstackConfigHowTo).

### Capabilities

A capability is an optional service that a port provides to applications, such as `audio` or `led`. A port declares a capability with `btstack_declare_port_capability`, supplying its source groups, port-local sources, include directories, compile definitions, and link dependencies.

Capabilities and `HAVE_*` macros can describe related aspects of a port, but they solve different problems:

| Use | Meaning | Effect |
| --- | --- | --- |
| `HAVE_*` macro | A C-level fact about the selected platform implementation. | Can control C compilation and activate conditional dependencies declared by a source group. |
| Capability | An application-facing service offered by the port. | Adds the build inputs required by that service when an application requests it. |

For example, `HAVE_PORTAUDIO` allows a port's `main.c` to select its PortAudio backend. The `audio` capability lets an application request audio without knowing whether the port uses PortAudio, an embedded driver, or another implementation. Discovering PortAudio and defining `HAVE_PORTAUDIO` alone does not make the `audio` capability available: the port must declare and integrate the service.

```cmake
find_package(PkgConfig REQUIRED)
pkg_check_modules(PORTAUDIO portaudio-2.0)

if(PORTAUDIO_FOUND)
    btstack_declare_port_capability(CAPABILITY audio
        GROUPS platform-posix-audio-portaudio platform-posix-wav
        DEFINES HAVE_PORTAUDIO
        INCLUDE_DIRECTORIES ${PORTAUDIO_INCLUDE_DIRS}
        LINK_DIRECTORIES ${PORTAUDIO_LIBRARY_DIRS}
        LINK_LIBRARIES ${PORTAUDIO_LIBRARIES})
endif()
```

The port detects PortAudio before declaring the capability. `INCLUDE_DIRECTORIES` supplies private paths to the application library’s port sources and group objects; `PUBLIC_INCLUDE_DIRECTORIES` is for headers also needed by targets linking that library. Defines, Public directories, link directories and libraries are propagated to the final executable only when the capability is requested. Group object targets are shared only when capability definitions and private include paths match.

### Needs

An application declares its dependencies following the 'NEEDS' keyword via `btstack_declare_application`. Each argument is one of the following:

- a source group, such as `gatt-server`;
- a configuration macro, such as `ENABLE_LE_PERIPHERAL` or `ENABLE_CLASSIC`; or
- a capability, such as `audio`.

For example:

```cmake
btstack_declare_application(gatt_counter
    SOURCES gatt_counter.c
    GATT_DB gatt_counter.gatt
    NEEDS gatt-server ENABLE_LE_PERIPHERAL)
```

Source groups express the BTstack implementation required by the application. Macro and capability requirements decide whether a port can support it. `NEEDS` only describes and validates requirements; it never enables a BTstack feature. To enable features you need to edit `btstack_config.h`. Optional services can be provided through port capabilities.

The dependencies for BTstack's examples are in `example/requirements.cmake`. An external project can use the same declaration format. Relative `SOURCES` and `GATT_DB` paths are resolved against the file that calls the `btstack_declare_application` function; absolute paths are unchanged. You can query the resolved values with `btstack_get_application_property(output application SOURCES)` or `btstack_get_application_property(output application GATT_DB)`.

### Resolver

The groups requested by the application and port are only a starting point. The resolver follows group dependencies to produce the complete source group set. For example, `gatt-server` also selects the ATT database, ATT dispatch, and LE support. `btstack_resolve_groups` returns the groups in dependency order, and `btstack_collect_group_configuration_requirements` reports their required configuration macros.

When CMake resolves an application for a port, it also checks the macro and capability entries in `NEEDS`. An application whose requirements are unavailable is excluded before CMake creates its targets.

#### Conditional dependencies

A selected group can pull in another group when an `ENABLE_*` or `HAVE_*` macro is defined. For example, `audio-player` pulls in `third-party-hxcmod` when the configuration enables MOD playback with `ENABLE_MODPLAYER`. The resolver follows such dependencies and places them before the groups that depend on them.

Declare these rules in `tool/cmake/BTstack.cmake` as macro and dependency group name pairs. The name has to be 'btstack_group_conditional_dependencies_' + the name of the group that owns the rule, using underscores instead of dashes.

The existing declaration for the `audio-player` group is:

```cmake
set(btstack_group_conditional_dependencies_audio_player
    ENABLE_MODPLAYER third-party-hxcmod)
```

## Configuring a port

A port represents one concrete combination of board, controller, SDK, and runtime. Its `CMakeLists.txt` is the integration point: it adds board-specific sources and SDK settings, chooses the BTstack implementation, evaluates the port configuration, declares optional services, and creates application targets.

The **baseline** is the common build foundation for that port. It contains the source groups and port-local sources that every application needs, such as the run loop, HCI transport, storage backend, chipset support, and the board's `main.c`. Each application's `NEEDS` then adds only the groups, macros, and capabilities specific to that application.

A port's `CMakeLists.txt` normally proceeds in these stages:

1. Set up the project, toolchain, and board SDK, then include `tool/cmake/BTstack.cmake`.
2. Declare the port with `btstack_declare_port`.
3. Discover optional dependencies and declare the capabilities they enable with `btstack_declare_port_capability`.
4. Register the port-wide configuration from `btstack_config.h` with `btstack_configure_port`.
5. Declare or include application requirements and filter applications for the port.
6. Define the baseline groups and board-local sources used by every application with `btstack_set_port_baseline`, then create the selected targets.
7. Optionally add diagnostic targets that show the resolved result with `btstack_add_info_targets`.

### Set up

Start the port's `CMakeLists.txt` like any other CMake project, then make the BTstack helpers available. Set `BTSTACK_ROOT` to the root of the BTstack checkout; the port can use this variable for source groups, platform files, and application requirements later in the file.

```cmake
cmake_minimum_required(VERSION 3.18)
project(BTstack-my-board C)

set(BTSTACK_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
include("${BTSTACK_ROOT}/tool/cmake/BTstack.cmake")
```

### Declare the port

Declare the port before calling any helper that stores or evaluates port-specific information. Its name identifies the board configuration in diagnostics and selects the default port for later helper calls.

```cmake
btstack_declare_port(my-board-h4)
```

### Declare the capabilities of optional dependencies

Discover SDK or system dependencies first, then declare a capability only when its dependency is available. A capability supplies the source groups, headers, definitions, and libraries that applications request through `NEEDS`. It does not make an application eligible by itself; the configuration macros must still support it.

```cmake
find_package(PkgConfig)
if(PkgConfig_FOUND)
    pkg_check_modules(PORTAUDIO portaudio-2.0)
endif()

if(PORTAUDIO_FOUND)
    btstack_declare_port_capability(
        CAPABILITY audio
        DEFINES HAVE_PORTAUDIO
        GROUPS platform-posix-audio-portaudio
        INCLUDE_DIRECTORIES ${PORTAUDIO_INCLUDE_DIRS}
        LINK_LIBRARIES ${PORTAUDIO_LIBRARIES})
endif()
```

### Register the port-wide configuration

`btstack_configure_port` normally preprocesses `btstack_config.h` at CMake configure time and registers the resulting `ENABLE_*` and `HAVE_*` macro names. Preprocessing supports conditional definitions and included headers, so CMake evaluates the same configuration logic as the compiler.

For Microsoft Visual Studio, we have not found a way to use its preprocessor to obtain the complete macro list needed by the resolver. The helper instead uses a limited parser for `btstack_config.h` that handles basic `#define`, `#ifdef`, `#ifndef`, and `#else` directives. It does not evaluate general `#if` expressions or included headers, so you need to keep the configuration compatible with this parser when using Microsoft Visual Studio.

Call it after declaring the port and before filtering applications:

```cmake
btstack_declare_port(my-port)
btstack_configure_port(
    CONFIG "${CMAKE_CURRENT_SOURCE_DIR}/btstack_config.h"
    DEFINITIONS ${MY_PORT_COMPILE_DEFINITIONS}
    INCLUDE_DIRECTORIES ${MY_PORT_CONFIG_INCLUDE_DIRECTORIES})
```

Pass port-wide definitions and include directories needed to preprocess `btstack_config.h` if needed. Apply the same settings to compilation yourself: `btstack_configure_port` uses them for configuration-time preprocessing, but does not add them to targets.

### Declare or include application requirements

Most ports include BTstack's shared application catalog `example/requirements.cmake`. It declares each application, its sources, and its `NEEDS`; no target is created at this stage. A port can also declare its own application with `btstack_declare_application` using the same format.

```cmake
include("${BTSTACK_ROOT}/example/requirements.cmake")

btstack_declare_application(my_diagnostic
    SOURCES my_diagnostic.c
    NEEDS gatt-server ENABLE_LE_PERIPHERAL)
```

### Filter applications for port

The application filter uses the port-wide macro set and declared capabilities to decide whether an application is eligible. Capability definitions are not used to make an otherwise unsupported application eligible.

For each eligible capability request, the filter preprocesses `btstack_config.h` again with the capability's definitions. This verifies that they do not change the `HAVE_*` or `ENABLE_*` macros used for selection. A change is a configuration error, not a different selection result. Later, selected targets receive the capability definitions and the compiler evaluates the final, potentially application-specific configuration.

Filter the declared applications after registering the configuration and optional capabilities. The helper retains only applications whose `NEEDS` are satisfied by this port; applications that require unsupported macros or capabilities are left out before targets are created.

```cmake
btstack_filter_applications_for_port(APPLICATIONS
    CANDIDATES ${btstack_declared_applications})
```

### Define the baseline

The baseline contains the groups and board-local files required by every application. Typical baseline groups provide the run loop, HCI transport, persistent storage, chipset support, and cryptography providers. Board-local files—such as `main.c`, UART implementation, controller firmware, and SDK sources—remain explicit because they belong to the board or project rather than the BTstack catalog.

The baseline must also cover dependencies that port code uses unconditionally. For example, a backend initialized unconditionally by `main.c` belongs in the baseline. If `main.c` initializes a backend only when a capability supplies a definition such as `HAVE_PORTAUDIO`, the capability can instead supply that backend for applications that request it.

Register the baseline once, after its variables have been defined and before creating application libraries:

```cmake
btstack_set_port_baseline(
    GROUPS ${MY_PORT_BASE_GROUPS}
    SOURCES ${MY_PORT_SOURCES}
    PUBLIC_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE_INCLUDE_DIRECTORIES ${MY_PORT_PRIVATE_INCLUDE_DIRECTORIES}
    PRIVATE_COMPILE_OPTIONS ${MY_PORT_COMPILE_OPTIONS}
    LINK_LIBRARIES ${MY_PORT_LIBRARIES})
```

`btstack_add_application_library` reads this registered baseline automatically. This keeps all port-wide build inputs in one place and makes each application call describe only the application it builds.

### Add diagnostic targets

After the application loop, call `btstack_add_info_targets` to add optional build targets for inspecting the resolved port configuration and application closures. These targets do not build Bluetooth applications; they explain which applications are selected and why.

```cmake
btstack_add_info_targets()
```

## Integration Workflow: add BTstack to an existing CMake project

Use this workflow when your project already has an executable target, board support, and toolchain configuration. `btstack_add_library` resolves the selected groups, validates the configuration, creates a static library, and links it to your application target.

For example, an LE GATT server using an HCI H4/UART controller and POSIX run loop can start with:

```cmake
# Point to the BTstack checkout.
set(BTSTACK_ROOT "${CMAKE_CURRENT_LIST_DIR}/third_party/btstack")
include("${BTSTACK_ROOT}/tool/cmake/BTstack.cmake")

# Create a BTstack library from the groups used by this project.
btstack_add_library(my_btstack
    CONFIG "${CMAKE_CURRENT_LIST_DIR}/config/btstack_config.h"
    GROUPS gatt-server hci-transport-h4 platform-posix-run-loop)

target_link_libraries(my_application PRIVATE my_btstack)
```

This is deliberately a starting point. Select the storage, chipset, and other groups required by your board and controller, and provide a matching `btstack_config.h`. Keep board-local and SDK sources in your own targets. For a complete POSIX H4 example, see `port/posix-h4/gatt-counter-standalone` and its README.

At configure time, `btstack_add_library` checks that `btstack_config.h` defines every `ENABLE_*` macro required by the selected groups. If preprocessing the header requires definitions or include paths, pass `CONFIG_DEFINITIONS` and `CONFIG_INCLUDE_DIRECTORIES`; the helper uses them for both validation and compilation. The configuration check runs at CMake configure time using the C compiler, so target-specific compiler flags and generator expressions are not available. Use the lower-level helpers if your SDK requires those settings.

To inspect the library before building the application:

```sh
cmake --build build --target library-info
```

The output lists requested and resolved groups, required and detected configuration macros, sources, and include paths. If a project creates more than one BTstack library, select one with `LIBRARY=my_btstack cmake --build build --target library-info`. With a multi-configuration generator, also pass `--config`.

If `btstack_add_library` does not fit your target layout, compose your own target with `btstack_resolve_groups` and the `btstack_collect_*` helpers. `btstack_target_warnings` can optionally apply BTstack's warning policy; the convenience helper does not modify project-wide warnings or suppress warnings in third-party sources.

## Port Workflow: author a BTstack port

Use this workflow when one board configuration should build multiple BTstack applications. First complete the port-configuration stages above: declare the port, discover and declare optional capabilities, and register its port-wide configuration. Then include application declarations, filter them for the port, register the baseline, and create the selected application targets.

```cmake
include("${BTSTACK_ROOT}/example/requirements.cmake")
set(APPLICATIONS ${btstack_declared_applications})
btstack_filter_applications_for_port(APPLICATIONS
    CANDIDATES ${APPLICATIONS})
```

For every selected application, `btstack_add_application_library` combines its resolved groups with the port baseline. Group objects are shared between applications with the same capability definitions; applications with different definition sets receive separate group objects. Other port compilation settings must remain compatible across applications.

Register the port baseline once before the application loop. The port still owns its final executable and board policy:

```cmake
btstack_set_port_baseline(
    GROUPS ${MY_PORT_BASE_GROUPS}
    SOURCES ${MY_PORT_SOURCES}
    PRIVATE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")

foreach(APPLICATION IN LISTS APPLICATIONS)
    btstack_add_application_library(
        TARGET btstack_${APPLICATION}_library
        APPLICATION ${APPLICATION})

    btstack_add_application_executable(${APPLICATION} APPLICATION ${APPLICATION})
    btstack_target_warnings(${APPLICATION} STRICT)
    target_link_libraries(${APPLICATION} PRIVATE btstack_${APPLICATION}_library)
endforeach()
```

For an application with a declared `GATT_DB`, `btstack_add_application_executable` automatically invokes `btstack_target_gatt`. It runs the GATT compiler, adds the generated header directory to the include path, and tracks imported `.gatt` files through a depfile. You can also call it directly for an existing target. The application library provides BTstack's standard public include paths; the port remains responsible for its configuration and SDK include paths.

### Inspect a configured port
After the application loop, add BTstack's diagnostic targets:

```cmake
btstack_add_info_targets()
```

After configuring the port, use these targets to inspect the result:

```sh
cmake --build build --target port-info
cmake --build build --target list-applications
APPLICATION=gatt_counter cmake --build build --target application-info
cmake --build build --target list-examples
EXAMPLE=gatt_counter cmake --build build --target example-info
cmake --build build --target group-graph
```

`port-info` prints the port-wide configuration macro names and declared capabilities. `list-applications` lists candidates for the current port, and `application-info` explains whether a named application is included. For an excluded application, it reports missing macros or capabilities; for an included one, it prints capability definitions and the complete source and include-directory lists. Capability definitions are passed to compilation, but are not a complete listing of the macros produced when the compiler preprocesses the application.

`list-examples` and `example-info` remain available for BTstack's built-in example workflow. `list-examples` groups examples by radio requirements. `group-graph` writes `btstack-groups.dot` to the build directory and, when Graphviz is installed, also creates an SVG diagram. Conditional dependencies appear as dashed arrows labelled with the macro that activates them.

## Reusing resolved data in another build system

Even if your project build does not use CMake — for example, when using IAR Embedded Workbench or Keil uVision — you can configure a representative BTstack port with CMake and use `example-info` as the authoritative resolved input list:

```sh
EXAMPLE=gatt_counter cmake --build build --target example-info
```

This output is a resolved snapshot of one port configuration, not a project generator. Use it when creating the project in the other build system:

1. Add every reported source file, including application files, port-local files, and generated firmware sources when present.
2. Add every reported include directory. Keep the port configuration directory containing `btstack_config.h` ahead of generic include paths.
3. Use the same preprocessor definitions and board SDK libraries as the reference CMake port.
4. Reproduce generated artifacts: run `compile_gatt.py` for a declared GATT database and perform any controller firmware conversion or download step required by the selected port.

Compiler flags, linker scripts, startup code, SDK integration, and debugger settings remain the responsibility of that build system.
