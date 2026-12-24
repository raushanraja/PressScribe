#pragma once

/* Build-time firmware version string. Injected by main/CMakeLists.txt as
 * the compile definition FIRMWARE_VERSION="<git describe --tags --always
 * --dirty output>"; falls back to "unknown" when git is unavailable
 * (including host-test builds, which do not run the IDF CMake). */
#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "unknown"
#endif
