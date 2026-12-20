#include "math_utils.hpp"
#include <cmath>
#include "offsets.hpp"

bool WorldToScreenEx(const Vec3& origin, Vec2& screen, const float* m, bool allowBehind, bool* outBehind) {
	if (m == nullptr)
		return false;

	const float w = origin.x * m[12] + origin.y * m[13] + origin.z * m[14] + m[15];
	if (!std::isfinite(w))
		return false;

	const bool behind = !(w > 0.0001f);
	if (outBehind != nullptr)
		*outBehind = behind;
	if (behind && !allowBehind)
		return false;



	float denom = behind ? -w : w;
	if (denom < 0.001f)
		denom = 0.001f;

	const float clipX = origin.x * m[0] + origin.y * m[1] + origin.z * m[2] + m[3];
	const float clipY = origin.x * m[4] + origin.y * m[5] + origin.z * m[6] + m[7];

	const float ndcX = clipX / denom;
	const float ndcY = clipY / denom;

	const float halfWidth = offsets.windowWidth * 0.5f;
	const float halfHeight = offsets.windowHeight * 0.5f;

	screen.x = (ndcX + 1.f) * halfWidth;
	screen.y = (1.f - ndcY) * halfHeight;
	return std::isfinite(screen.x) && std::isfinite(screen.y);
}

bool WorldToScreen(const Vec3& origin, Vec2& screen, const float* m) {
	return WorldToScreenEx(origin, screen, m, false, nullptr);
}

bool IsOnScreen(const Vec2& screen, float margin) {
	return screen.x >= -margin && screen.x <= offsets.windowWidth + margin &&
		screen.y >= -margin && screen.y <= offsets.windowHeight + margin;
}

float getDistanceToEnemy3D(const Vec3& absCoords) {
	return std::sqrt(absCoords.x * absCoords.x + absCoords.y * absCoords.y + absCoords.z * absCoords.z);
}

float getDistance2D(const Vec2& a, const Vec2& b) {
	const float dx = a.x - b.x;
	const float dy = a.y - b.y;
	return std::sqrt(dx * dx + dy * dy);
}

float getDistanceToCenter(const Vec2& screenPos) {
	const Vec2 center{ offsets.windowWidth * 0.5f, offsets.windowHeight * 0.5f };
	return getDistance2D(screenPos, center);
}
