#pragma once

#include "datatypes.hpp"

bool WorldToScreen(const Vec3& origin, Vec2& screen, const float* matrix);



bool WorldToScreenEx(const Vec3& origin, Vec2& screen, const float* matrix, bool allowBehind, bool* outBehind = nullptr);
bool IsOnScreen(const Vec2& screen, float margin = 0.f);
float getDistanceToEnemy3D(const Vec3& absCoords);
float getDistance2D(const Vec2& a, const Vec2& b);
float getDistanceToCenter(const Vec2& screenPos);
