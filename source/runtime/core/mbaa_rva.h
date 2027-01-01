#pragma once
// Steam x86 (PE timestamp 586E1804) core image-relative addresses (RVAs).
// Object fields, on-disk offsets, and preferred virtual addresses stay separate.

namespace mbaa::rva {
namespace image {
inline constexpr unsigned kSize = 0xF3E000;
inline constexpr unsigned kEntry = 0x130982;
inline constexpr unsigned kRdata = 0x16B000;
} // namespace image
namespace menu {
inline constexpr unsigned kScreen = 0x1CA9B4;
inline constexpr unsigned kManager = 0x1CB5B0;
} // namespace menu
namespace input {
inline constexpr unsigned kWindow = 0x3B456C;
inline constexpr unsigned kKeys = 0x1BB6F0;
inline constexpr unsigned kDevices = 0x1BB800;
inline constexpr unsigned kProfiles = 0x3D5490;
inline constexpr unsigned kManager = 0x1CA9B8;
inline constexpr unsigned kProvider = 0x3D4DF4;
inline constexpr unsigned kRecords = 0x3D8890;
inline constexpr unsigned kPoll = 0x076200;
inline constexpr unsigned kMap = 0x076240;
} // namespace input
namespace css {
inline constexpr unsigned kSelector = 0x3DAA20;
inline constexpr unsigned kGridReady = 0x3D8CB0;
inline constexpr unsigned kGridFrame = 0x3D8CC4;
inline constexpr unsigned kStageClock = 0x41E95C;
} // namespace css
namespace battle {
inline constexpr unsigned kMode = 0x1CA794;
inline constexpr unsigned kRecording = 0x3E9B94;
inline constexpr unsigned kFighters = 0x1BC370;
inline constexpr unsigned kStats = 0x1BF000;
} // namespace battle
namespace audio {
inline constexpr unsigned kStopBgm = 0x121680;
} // namespace audio
namespace d3d {
inline constexpr unsigned kDevice = 0x3CDB08;
inline constexpr unsigned kDrawQuad = 0x06C160;
} // namespace d3d
namespace sites {
inline constexpr unsigned kGridStep = 0x07F647;
inline constexpr unsigned kStageStep = 0x07FFE8;
inline constexpr unsigned kQuotesTransition = 0x0932EB;
} // namespace sites
} // namespace mbaa::rva
