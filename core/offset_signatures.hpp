#pragma once



namespace offsetsig {
	constexpr const char* kEntityList = "48 89 0D ${'} E9 ${} CC";
	constexpr const char* kLocalPlayerController = "48 8B 05 ${'} 41 89 BE";
	constexpr const char* kViewMatrix = "48 8D 0D ${'} 48 C1 E0 06";
	constexpr const char* kSensitivity = "48 8D 0D ${[8]'} 0F 57 C9 0F 28 F0 F3 0F 2A D7 F3 0F 2A CD F3 0F 5E D1";
	constexpr const char* kCSGOInput = "48 89 05 ${'} 0F 57 C0 0F 11 05";
	constexpr const char* kViewAnglesDelta = "F2 42 0F 10 84 28 u4";
	constexpr const char* kPrediction = "48 8D 05 ${'} C3 CC CC CC CC CC CC CC CC 40 53 56 41 54";
	constexpr const char* kLocalPlayerPawnDelta = "4C 39 B6 u4 74 ? 44 88 BE";
	constexpr const char* kWindowWidth = "8B 05 ${'} 89 07";
	constexpr const char* kWindowHeight = "8B 05 ${'} 89 03";
}
