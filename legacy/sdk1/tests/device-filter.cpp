#include "../src/legacy-device-filter.h"
static_assert(rsimpl::is_sdk1_legacy_camera(0x8086, 0x0a66), "F200");
static_assert(rsimpl::is_sdk1_legacy_camera(0x8086, 0x0a80), "R200");
static_assert(rsimpl::is_sdk1_legacy_camera(0x8086, 0x0abf), "LR200");
static_assert(rsimpl::is_sdk1_legacy_camera(0x8086, 0x0acb), "ZR300");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x8086, 0x0b5c), "D455 stays SDK2");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x8086, 0x0b64), "L515 stays SDK2");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x8086, 0x0aa5), "SR300 stays SDK2");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x8086, 0x0b48), "SR305 stays SDK2");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x8086, 0x0b37), "T265 stays SDK2");
static_assert(!rsimpl::is_sdk1_legacy_camera(0x1234, 0x0a80), "Other vendor");
int main() { return 0; }
