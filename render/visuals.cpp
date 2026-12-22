#include "visuals.hpp"

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>
#include <numbers>
#include <string>
#include <vector>

#include "imgui.hpp"
#include "log.hpp"
#include "math_utils.hpp"
#include "memory_utils.hpp"
#include "offsets.hpp"
#include "options.hpp"

namespace {
	const ImColor kHealthColor(50, 205, 50, 255);


	enum ShotHitType : int {
		kShotNone = 0,
		kShotHead = 1,
		kShotNeck = 2,
		kShotBody = 3,
	};

	constexpr float kHeadRadius = 6.5f;
	constexpr float kNeckRadius = 4.5f;
	constexpr float kPelvisRadius = 9.0f;
	constexpr float kChestRadius = 9.5f;
	constexpr float kUpperChestRadius = 7.5f;
	constexpr float kShotMaxDistance = 3000.f;
	constexpr float kDegToRad = 0.017453292519943295f;

	ImDrawList* BgDrawList() {
		return ImGui::GetBackgroundDrawList();
	}

	void DrawBoneLine(const BoneJointPos& a, const BoneJointPos& b, ImU32 color) {
		if (!a.IsVisible || !b.IsVisible)
			return;
		BgDrawList()->AddLine(a.ScreenPos, b.ScreenPos, color, 1.5f);
	}


	bool RaySphere(const Vec3& origin, const Vec3& dir, const Vec3& center, float radius, float& outT) {
		const float ocx = origin.x - center.x;
		const float ocy = origin.y - center.y;
		const float ocz = origin.z - center.z;
		const float b = ocx * dir.x + ocy * dir.y + ocz * dir.z;
		const float c = ocx * ocx + ocy * ocy + ocz * ocz - radius * radius;
		const float disc = b * b - c;
		if (disc < 0.f)
			return false;
		const float sq = std::sqrt(disc);
		float t = -b - sq;
		if (t < 0.f)
			t = -b + sq;
		if (t < 0.f)
			return false;
		outT = t;
		return true;
	}


	bool RayCapsule(const Vec3& origin, const Vec3& dir, const Vec3& a, const Vec3& b, float radius, float& outT) {
		const float abx = b.x - a.x;
		const float aby = b.y - a.y;
		const float abz = b.z - a.z;
		const float length = std::sqrt(abx * abx + aby * aby + abz * abz);
		if (length < 0.01f)
			return RaySphere(origin, dir, a, radius, outT);

		const int steps = std::clamp(static_cast<int>(length / (radius * 0.5f)), 1, 12);
		bool hit = false;
		float best = 1e30f;
		for (int i = 0; i <= steps; ++i) {
			const float f = static_cast<float>(i) / static_cast<float>(steps);
			const Vec3 center{ a.x + abx * f, a.y + aby * f, a.z + abz * f };
			float t = 0.f;
			if (RaySphere(origin, dir, center, radius, t) && t < best) {
				best = t;
				hit = true;
			}
		}
		if (hit)
			outT = best;
		return hit;
	}

	bool GetBoneWorld(const game::CSplayerPawn& pawn, int boneIndex, Vec3& out) {
		if (pawn.BonePosList.size() <= static_cast<size_t>(boneIndex))
			return false;
		const Vec3& pos = pawn.BonePosList[boneIndex].Pos;
		if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z))
			return false;
		if (pos.x == 0.f && pos.y == 0.f && pos.z == 0.f)
			return false;
		out = pos;
		return true;
	}


	void TestEnemyRay(const Vec3& origin, const Vec3& dir, const game::CSplayerPawn& enemy, float& bestT, int& bestType) {
		Vec3 headPos{}, neckPos{}, spine1{}, spine2{}, pelvisPos{};
		const bool hasHead = GetBoneWorld(enemy, head, headPos);
		const bool hasNeck = GetBoneWorld(enemy, neck_0, neckPos);
		const bool hasSpine1 = GetBoneWorld(enemy, spine_1, spine1);
		const bool hasSpine2 = GetBoneWorld(enemy, spine_2, spine2);
		const bool hasPelvis = GetBoneWorld(enemy, pelvis, pelvisPos);

		float t = 0.f;
		if (hasHead && RaySphere(origin, dir, headPos, kHeadRadius, t) && t < bestT) {
			bestT = t;
			bestType = kShotHead;
		}
		if (hasHead && hasNeck && RayCapsule(origin, dir, neckPos, headPos, kNeckRadius, t) && t < bestT) {
			bestT = t;
			bestType = kShotNeck;
		}
		if (hasPelvis && hasSpine2 && RayCapsule(origin, dir, pelvisPos, spine2, kPelvisRadius, t) && t < bestT) {
			bestT = t;
			bestType = kShotBody;
		}
		if (hasSpine2 && hasSpine1 && RayCapsule(origin, dir, spine2, spine1, kChestRadius, t) && t < bestT) {
			bestT = t;
			bestType = kShotBody;
		}
		if (hasSpine1 && hasNeck && RayCapsule(origin, dir, spine1, neckPos, kUpperChestRadius, t) && t < bestT) {
			bestT = t;
			bestType = kShotBody;
		}
	}

	bool IsFiniteVec2(const Vec2& v) {
		return std::isfinite(v.x) && std::isfinite(v.y);
	}

	bool IsFiniteVec3(const Vec3& v) {
		return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
	}

	float ClampF(float value, float lo, float hi) {
		return value < lo ? lo : (value > hi ? hi : value);
	}


	constexpr float kMinOffscreenBoxHeight = 28.f;


	bool SegmentIntersectsRect(const Vec2& a, const Vec2& b, float left, float top, float right, float bottom) {
		float t0 = 0.f;
		float t1 = 1.f;
		const float dx = b.x - a.x;
		const float dy = b.y - a.y;
		auto clip = [&](float p, float q) -> bool {
			if (p == 0.f)
				return q >= 0.f;
			const float r = q / p;
			if (p < 0.f) {
				if (r > t1)
					return false;
				if (r > t0)
					t0 = r;
			}
			else {
				if (r < t0)
					return false;
				if (r < t1)
					t1 = r;
			}
			return true;
		};
		return clip(-dx, a.x - left) && clip(dx, right - a.x) &&
			clip(-dy, a.y - top) && clip(dy, bottom - a.y);
	}
}

bool startEsp(const Matrix& viewMatrix, game::CSplayerPawn& playerPawn, std::string& entityName, bool teammate) {
	if (!menu::bEnableESP)
		return false;


	if (menu::espTeamMode == 0 && teammate)
		return false;
	if (menu::espTeamMode == 1 && !teammate)
		return false;


	if (!playerPawn.feetValid || !playerPawn.headValid ||
		!IsFiniteVec3(playerPawn.headPos) || !IsFiniteVec3(playerPawn.feetPos))
		return false;

	Vec2 screenFeetCoords;
	Vec2 screenHeadCoords;
	bool headBehind = false;
	bool feetBehind = false;

	if (!WorldToScreenEx(playerPawn.headPos, screenHeadCoords, viewMatrix.VMatrix, true, &headBehind))
		return false;
	if (!WorldToScreenEx(playerPawn.feetPos, screenFeetCoords, viewMatrix.VMatrix, true, &feetBehind))
		return false;
	if (!IsFiniteVec2(screenHeadCoords) || !IsFiniteVec2(screenFeetCoords))
		return false;



	constexpr float kEdgeMargin = 2.f;
	const float screenW = static_cast<float>(offsets.windowWidth);
	const float screenH = static_cast<float>(offsets.windowHeight);
	const bool anyBehind = headBehind || feetBehind;
	const bool headOnScreen = !headBehind && IsOnScreen(screenHeadCoords, kEdgeMargin);
	const bool feetOnScreen = !feetBehind && IsOnScreen(screenFeetCoords, kEdgeMargin);
	const bool segmentOnScreen = !anyBehind &&
		SegmentIntersectsRect(screenHeadCoords, screenFeetCoords, -kEdgeMargin, -kEdgeMargin, screenW + kEdgeMargin, screenH + kEdgeMargin);
	const bool onScreen = headOnScreen || feetOnScreen || segmentOnScreen;
	if (!onScreen && !anyBehind)
		return false;



	auto clampToExpanded = [&](const Vec2& p) {
		return Vec2(
			ClampF(p.x, -screenW * 0.5f, screenW * 1.5f),
			ClampF(p.y, -screenH * 0.5f, screenH * 1.5f));
	};
	Vec2 boxHead = clampToExpanded(screenHeadCoords);
	Vec2 boxFeet = clampToExpanded(screenFeetCoords);
	if (!IsFiniteVec2(boxHead) || !IsFiniteVec2(boxFeet))
		return false;

	if (anyBehind) {


		const Vec2 screenCenter(screenW * 0.5f, screenH * 0.5f);
		Vec2 center((boxHead.x + boxFeet.x) * 0.5f, (boxHead.y + boxFeet.y) * 0.5f);
		float dx = center.x - screenCenter.x;
		float dy = center.y - screenCenter.y;
		const float len = std::sqrt(dx * dx + dy * dy);
		const float minRadius = std::min(screenW, screenH) * 0.42f;
		if (len < 1.f) {
			dx = 0.f;
			dy = 1.f;
		}
		else {
			dx /= len;
			dy /= len;
		}
		if (len < minRadius) {
			center.x = screenCenter.x + dx * minRadius;
			center.y = screenCenter.y + dy * minRadius;
		}
		center.x = ClampF(center.x, 32.f, screenW - 32.f);
		center.y = ClampF(center.y, 32.f, screenH - 32.f);
		float height = std::max(boxFeet.y - boxHead.y, kMinOffscreenBoxHeight);
		height = std::min(height, screenH * 0.5f);
		boxHead = Vec2(center.x, center.y - height * 0.5f);
		boxFeet = Vec2(center.x, center.y + height * 0.5f);
	}
	else if (!onScreen) {

		if (boxFeet.y - boxHead.y < kMinOffscreenBoxHeight) {
			const float midY = (boxHead.y + boxFeet.y) * 0.5f;
			boxHead.y = midY - kMinOffscreenBoxHeight * 0.5f;
			boxFeet.y = midY + kMinOffscreenBoxHeight * 0.5f;
		}
	}
	else if (boxFeet.y - boxHead.y <= 1.f) {
		return false;
	}

	const ImColor lineColor = teammate ? ImColor(options::snapLinesColorTeam) : ImColor(options::snapLinesColor);
	const ImColor boxFillColor = teammate ? ImColor(options::boxes2DFillColorTeam) : ImColor(options::boxes2DFillColor);
	const ImColor boxLineColor = teammate ? ImColor(options::boxes2DLinesColorTeam) : ImColor(options::boxes2DLinesColor);
	const ImColor box3DLineColor = teammate ? ImColor(options::boxes3DLinesColorTeam) : ImColor(options::boxes3DLinesColor);
	const ImColor skeletonColor = teammate ? ImColor(options::skeletonColorTeam) : ImColor(options::skeletonColor);

	if (menu::bEnableBox2D)
		drawBox2D(boxHead, boxFeet, boxFillColor, boxLineColor);
	if (menu::bEnableLines)
		drawLines(boxFeet, lineColor);
	if (menu::bEnableBox3D)
		drawBox3D(viewMatrix, playerPawn.feetPos, playerPawn.headPos, box3DLineColor);
	if (menu::bEnableSkeleton)
		drawSkeleton(playerPawn, skeletonColor);
	if (menu::bEnableHealth)
		drawHealth(boxHead, boxFeet, playerPawn.playerHealth);
	if (menu::bEnableDirection && playerPawn.headValid) {
		drawViewDirection(boxHead, playerPawn.viewAngles,
			playerPawn.headPos, viewMatrix, ImColor(options::directionColor));
	}
	if (menu::bEnableName && !entityName.empty())
		drawName(boxHead, entityName);

	return true;
}

bool drawTracer(const game::CSplayerPawn& playerPawn, bool teammate, const Matrix& viewMatrix) {
	if (!menu::bEnableTracers)
		return false;


	if (menu::tracerTeamMode == 0 && teammate)
		return false;
	if (menu::tracerTeamMode == 1 && !teammate)
		return false;



	Vec3 headWorld{};
	bool haveHead = false;
	const auto& bones = playerPawn.BonePosList;
	if (bones.size() > static_cast<size_t>(head)) {
		const Vec3& bonePos = bones[head].Pos;
		if (IsFiniteVec3(bonePos) && !(bonePos.x == 0.f && bonePos.y == 0.f && bonePos.z == 0.f)) {
			headWorld = bonePos;
			haveHead = true;
		}
	}
	if (!haveHead && playerPawn.headValid && IsFiniteVec3(playerPawn.headPos)) {
		headWorld = playerPawn.headPos;
		haveHead = true;
	}
	if (!haveHead)
		return false;

	Vec2 target{};
	bool behind = false;
	if (!WorldToScreenEx(headWorld, target, viewMatrix.VMatrix, true, &behind))
		return false;
	if (!IsFiniteVec2(target))
		return false;

	const float screenW = static_cast<float>(offsets.windowWidth);
	const float screenH = static_cast<float>(offsets.windowHeight);
	const Vec2 screenCenter(screenW * 0.5f, screenH * 0.5f);
	if (behind) {


		float dx = target.x - screenCenter.x;
		float dy = target.y - screenCenter.y;
		const float len = std::sqrt(dx * dx + dy * dy);
		const float minRadius = std::max(screenW, screenH) * 0.6f;
		if (len < 1.f) {
			dx = 0.f;
			dy = 1.f;
		}
		else {
			dx /= len;
			dy /= len;
		}
		const float radius = std::max(len, minRadius);
		target.x = screenCenter.x + dx * radius;
		target.y = screenCenter.y + dy * radius;
	}



	const float marginX = screenW * 0.5f;
	const float marginY = screenH * 0.5f;
	target.x = ClampF(target.x, -marginX, screenW + marginX);
	target.y = ClampF(target.y, -marginY, screenH + marginY);

	const ImVec2 center(offsets.windowWidth * 0.5f, offsets.windowHeight * 0.5f);
	const ImU32 color = teammate
		? static_cast<ImU32>(ImColor(options::tracersColorTeam))
		: static_cast<ImU32>(ImColor(options::tracersColor));
	BgDrawList()->AddLine(center, ImVec2(target.x, target.y), color, 1.8f);
	return true;
}

void drawShotLine(const Matrix& viewMatrix, const Vec3& eyePos, const Vec2& viewAngles,
	const std::vector<game::CSplayerPawn*>& enemies) {
	if (!menu::bEnableShotLine)
		return;
	if (!std::isfinite(eyePos.x) || !std::isfinite(eyePos.y) || !std::isfinite(eyePos.z))
		return;
	if (!std::isfinite(viewAngles.x) || !std::isfinite(viewAngles.y))
		return;


	const float pitch = std::clamp(viewAngles.x, -89.f, 89.f) * kDegToRad;
	const float yaw = viewAngles.y * kDegToRad;
	const float cosPitch = std::cos(pitch);
	const Vec3 dir{ cosPitch * std::cos(yaw), cosPitch * std::sin(yaw), -std::sin(pitch) };

	float bestT = kShotMaxDistance;
	int hitType = kShotNone;
	for (const game::CSplayerPawn* enemy : enemies) {
		if (enemy != nullptr)
			TestEnemyRay(eyePos, dir, *enemy, bestT, hitType);
	}

	const Vec3 impact{ eyePos.x + dir.x * bestT, eyePos.y + dir.y * bestT, eyePos.z + dir.z * bestT };
	Vec2 impactScreen{};
	if (!WorldToScreen(impact, impactScreen, viewMatrix.VMatrix))
		return;



	const Vec3 right{ std::sin(yaw), -std::cos(yaw), 0.f };
	const Vec3 muzzle{
		eyePos.x + dir.x * 18.f + right.x * 7.f,
		eyePos.y + dir.y * 18.f + right.y * 7.f,
		eyePos.z + dir.z * 18.f - 6.f
	};
	Vec2 muzzleScreen{};
	const ImU32 lineColor = ImColor(options::shotLineColor);
	ImDrawList* drawList = BgDrawList();
	if (WorldToScreen(muzzle, muzzleScreen, viewMatrix.VMatrix) && IsOnScreen(muzzleScreen, 0.f)) {
		const ImVec2 muzzlePos(muzzleScreen.x, muzzleScreen.y);
		const ImVec2 impactPos(impactScreen.x, impactScreen.y);
		drawList->AddLine(muzzlePos, impactPos, lineColor, 1.8f);
		drawList->AddCircleFilled(muzzlePos, 3.f, lineColor, 12);
	}

	ImU32 markerColor = IM_COL32(220, 235, 255, 220);
	float markerRadius = 6.f;
	switch (hitType) {
	case kShotHead:
		markerColor = IM_COL32(255, 60, 60, 255);
		markerRadius = 7.5f;
		break;
	case kShotNeck:
		markerColor = IM_COL32(255, 140, 0, 255);
		markerRadius = 6.5f;
		break;
	case kShotBody:
		markerColor = IM_COL32(255, 220, 60, 255);
		markerRadius = 6.5f;
		break;
	default:
		break;
	}
	const ImVec2 impactPos(impactScreen.x, impactScreen.y);
	drawList->AddCircle(impactPos, markerRadius, markerColor, 24, 2.2f);
	drawList->AddCircleFilled(impactPos, 2.2f, markerColor, 12);
}




namespace {
	struct TintEntry {
		uintptr_t entity = 0;
		uintptr_t identity = 0;
		uint64_t stamp = 0;
		uint32_t lastColor = 0;
	};
	constexpr size_t kMaxTintedEntities = 160;
	TintEntry g_tinted[kMaxTintedEntities]{};
	size_t g_tintedCount = 0;
	uint64_t g_chamsStamp = 0;

	struct ChamsWorldEntry {
		uintptr_t entity = 0;
		uintptr_t identity = 0;
		int index = 0;
		uint8_t kind = 0;
		char label[24]{};
	};
	constexpr size_t kMaxChamsWorld = 192;
	ChamsWorldEntry g_chamsWorld[kMaxChamsWorld]{};
	size_t g_chamsWorldCount = 0;
	std::chrono::steady_clock::time_point g_chamsLastScan{};

	uint32_t PackColorRGBA(const ImVec4& color, uint8_t forceAlpha = 0) {
		auto toByte = [](float v) -> uint32_t {
			return static_cast<uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f);
		};
		const uint32_t a = forceAlpha != 0 ? static_cast<uint32_t>(forceAlpha) : toByte(color.w);
		return toByte(color.x) | (toByte(color.y) << 8) | (toByte(color.z) << 16) | (a << 24);
	}

	uintptr_t EntityIdentity(uintptr_t entity) {
		const auto& f = offsets.fields;
		if (entity == 0 || f.entityIdentity == 0)
			return 0;
		return mem.Read<uintptr_t>(entity + f.entityIdentity);
	}

	void RestoreEntityTint(uintptr_t entity) {
		const auto& f = offsets.fields;
		if (entity == 0 || f.clrRender == 0)
			return;
		constexpr uint32_t kWhite = 0xFFFFFFFFu;
		mem.Write<uint32_t>(entity + f.clrRender, kWhite);
	}

	void ApplyEntityTint(uintptr_t entity, const ImVec4& color) {
		const auto& f = offsets.fields;
		if (entity == 0 || f.clrRender == 0)
			return;

		const uintptr_t identity = EntityIdentity(entity);
		const uint32_t packed = PackColorRGBA(color, 255);

		for (size_t i = 0; i < g_tintedCount; ++i) {
			if (g_tinted[i].entity == entity) {
				g_tinted[i].identity = identity;
				g_tinted[i].stamp = g_chamsStamp;
				if (g_tinted[i].lastColor != packed) {
					mem.Write<uint32_t>(entity + f.clrRender, packed);
					g_tinted[i].lastColor = packed;
				}
				return;
			}
		}

		if (g_tintedCount >= kMaxTintedEntities)
			return;

		mem.Write<uint32_t>(entity + f.clrRender, packed);
		TintEntry& e = g_tinted[g_tintedCount++];
		e.entity = entity;
		e.identity = identity;
		e.stamp = g_chamsStamp;
		e.lastColor = packed;
	}

	void SweepEntityTints() {
		constexpr uint64_t kGraceFrames = 4;
		for (size_t i = 0; i < g_tintedCount; ) {
			const TintEntry entry = g_tinted[i];
			const uintptr_t identity = EntityIdentity(entry.entity);
			const bool sameEntity = (entry.identity == 0 && identity == 0) ||
				(entry.identity != 0 && identity == entry.identity);
			const bool expired = (g_chamsStamp > entry.stamp) && ((g_chamsStamp - entry.stamp) >= kGraceFrames);
			if (!sameEntity || expired) {
				if (sameEntity)
					RestoreEntityTint(entry.entity);
				g_tinted[i] = g_tinted[g_tintedCount - 1];
				g_tinted[g_tintedCount - 1] = TintEntry{};
				--g_tintedCount;
				continue;
			}
			++i;
		}
	}

	void ClearAllEntityTints() {
		for (size_t i = 0; i < g_tintedCount; ++i) {
			const uintptr_t identity = EntityIdentity(g_tinted[i].entity);
			if (g_tinted[i].identity == 0 || identity == g_tinted[i].identity)
				RestoreEntityTint(g_tinted[i].entity);
		}
		g_tintedCount = 0;
	}

	struct ChamsPalette {
		ImU32 fill = 0;
		ImU32 coreHighlight = 0;
		ImU32 outline = 0;
		ImU32 glowOuter = 0;
		ImU32 glowInner = 0;
		ImU32 wireGrid = 0;
		int style = 0;
	};


	void DrawConnectedLimbStyled(ImDrawList* draw, const Vec2& a, const Vec2& b, const Vec2& c,
		float rA, float rB, float rC, const ChamsPalette& pal, bool drawEndFoot) {
		auto unitPerp = [](const Vec2& p0, const Vec2& p1, Vec2& outN) -> bool {
			const float dx = p1.x - p0.x;
			const float dy = p1.y - p0.y;
			const float len = std::hypot(dx, dy);
			if (len < 0.5f)
				return false;
			outN = Vec2{ -dy / len, dx / len };
			return true;
		};

		Vec2 n1{}, n2{};
		const bool ok1 = unitPerp(a, b, n1);
		const bool ok2 = unitPerp(b, c, n2);
		if (!ok1 && !ok2)
			return;
		if (!ok1) n1 = n2;
		if (!ok2) n2 = n1;

		Vec2 nMid{ n1.x + n2.x, n1.y + n2.y };
		const float midLen = std::hypot(nMid.x, nMid.y);
		if (midLen > 0.25f) {
			nMid.x /= midLen;
			nMid.y /= midLen;
		}
		else {
			nMid = n1;
		}

		const ImVec2 aL(a.x + n1.x * rA, a.y + n1.y * rA);
		const ImVec2 aR(a.x - n1.x * rA, a.y - n1.y * rA);
		const ImVec2 bL(b.x + nMid.x * rB, b.y + nMid.y * rB);
		const ImVec2 bR(b.x - nMid.x * rB, b.y - nMid.y * rB);
		const ImVec2 cL(c.x + n2.x * rC, c.y + n2.y * rC);
		const ImVec2 cR(c.x - n2.x * rC, c.y - n2.y * rC);


		if (pal.style == 0) {
			draw->AddLine(aL, bL, pal.glowOuter, 4.5f);
			draw->AddLine(bL, cL, pal.glowOuter, 4.5f);
			draw->AddLine(aR, bR, pal.glowOuter, 4.5f);
			draw->AddLine(bR, cR, pal.glowOuter, 4.5f);
			draw->AddLine(aL, bL, pal.glowInner, 2.4f);
			draw->AddLine(bL, cL, pal.glowInner, 2.4f);
			draw->AddLine(aR, bR, pal.glowInner, 2.4f);
			draw->AddLine(bR, cR, pal.glowInner, 2.4f);
		}


		draw->AddQuadFilled(aL, bL, bR, aR, pal.fill);
		draw->AddQuadFilled(bL, cL, cR, bR, pal.fill);


		if (pal.style == 0 || pal.style == 1) {
			const float k = pal.style == 0 ? 0.42f : 0.30f;
			const ImVec2 iaL(a.x + n1.x * (rA * k), a.y + n1.y * (rA * k));
			const ImVec2 iaR(a.x - n1.x * (rA * k), a.y - n1.y * (rA * k));
			const ImVec2 ibL(b.x + nMid.x * (rB * k), b.y + nMid.y * (rB * k));
			const ImVec2 ibR(b.x - nMid.x * (rB * k), b.y - nMid.y * (rB * k));
			const ImVec2 icL(c.x + n2.x * (rC * k), c.y + n2.y * (rC * k));
			const ImVec2 icR(c.x - n2.x * (rC * k), c.y - n2.y * (rC * k));
			draw->AddQuadFilled(iaL, ibL, ibR, iaR, pal.coreHighlight);
			draw->AddQuadFilled(ibL, icL, icR, ibR, pal.coreHighlight);
		}
		else if (pal.style == 2) {

			draw->AddLine(aL, bR, pal.wireGrid, 1.0f);
			draw->AddLine(aR, bL, pal.wireGrid, 1.0f);
			draw->AddLine(bL, cR, pal.wireGrid, 1.0f);
			draw->AddLine(bR, cL, pal.wireGrid, 1.0f);
			draw->AddLine(bL, bR, pal.outline, 1.1f);
		}

		const float lineW = pal.style == 1 ? 1.6f : 1.3f;
		draw->AddLine(aL, bL, pal.outline, lineW);
		draw->AddLine(bL, cL, pal.outline, lineW);
		draw->AddLine(aR, bR, pal.outline, lineW);
		draw->AddLine(bR, cR, pal.outline, lineW);
		if (drawEndFoot)
			draw->AddLine(cL, cR, pal.outline, lineW + 0.2f);
	}

	void DrawSingleLimbStyled(ImDrawList* draw, const Vec2& a, const Vec2& b, float rA, float rB, const ChamsPalette& pal) {
		const float dx = b.x - a.x;
		const float dy = b.y - a.y;
		const float len = std::hypot(dx, dy);
		if (len < 0.5f)
			return;
		const float nx = -dy / len;
		const float ny = dx / len;
		const ImVec2 aL(a.x + nx * rA, a.y + ny * rA);
		const ImVec2 aR(a.x - nx * rA, a.y - ny * rA);
		const ImVec2 bL(b.x + nx * rB, b.y + ny * rB);
		const ImVec2 bR(b.x - nx * rB, b.y - ny * rB);

		if (pal.style == 0) {
			draw->AddLine(aL, bL, pal.glowOuter, 4.2f);
			draw->AddLine(aR, bR, pal.glowOuter, 4.2f);
		}
		draw->AddQuadFilled(aL, bL, bR, aR, pal.fill);
		if (pal.style == 2) {
			draw->AddLine(aL, bR, pal.wireGrid, 1.0f);
			draw->AddLine(aR, bL, pal.wireGrid, 1.0f);
		}
		draw->AddLine(aL, bL, pal.outline, 1.3f);
		draw->AddLine(aR, bR, pal.outline, 1.3f);
		draw->AddLine(bL, bR, pal.outline, 1.3f);
	}

	void DrawCleanChamsModel(ImDrawList* draw, const Matrix& viewMatrix, const game::CSplayerPawn& pawn,
		const Vec3& anchorWorld, float pxPerUnit, const ChamsPalette& pal) {
		const auto& bones = pawn.BonePosList;
		const float maxW = static_cast<float>(offsets.windowWidth) + 200.f;
		const float maxH = static_cast<float>(offsets.windowHeight) + 200.f;

		auto ok = [&](int idx) -> bool {
			if (static_cast<size_t>(idx) >= bones.size())
				return false;
			const BoneJointPos& b = bones[idx];
			if (!b.IsVisible || !IsFiniteVec2(b.ScreenPos) || !IsFiniteVec3(b.Pos))
				return false;
			if (b.Pos.x == 0.f && b.Pos.y == 0.f && b.Pos.z == 0.f)
				return false;
			const float dx = b.Pos.x - anchorWorld.x;
			const float dy = b.Pos.y - anchorWorld.y;
			const float dz = b.Pos.z - anchorWorld.z;
			if (dx * dx + dy * dy + dz * dz > 115.f * 115.f)
				return false;
			if (b.ScreenPos.x < -200.f || b.ScreenPos.x > maxW || b.ScreenPos.y < -200.f || b.ScreenPos.y > maxH)
				return false;
			return true;
		};
		auto dist3 = [](const Vec3& a, const Vec3& b) -> float {
			const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
			return std::sqrt(dx * dx + dy * dy + dz * dz);
		};

		Vec3 sideDir{ 1.f, 0.f, 0.f };
		if (ok(arm_upper_L) && ok(arm_upper_R)) {
			const Vec3 diff = bones[arm_upper_R].Pos - bones[arm_upper_L].Pos;
			const float d = std::hypot(diff.x, diff.y);
			if (d > 1.f)
				sideDir = Vec3{ diff.x / d, diff.y / d, 0.f };
		}

		Vec3 waistW{};
		bool hasWaist = false;
		if (ok(pelvis) && (!pawn.feetValid || bones[pelvis].Pos.z >= pawn.feetPos.z + 15.f)) {
			waistW = bones[pelvis].Pos;
			hasWaist = true;
		}
		else if (ok(leg_upper_L) && ok(leg_upper_R)) {
			waistW = Vec3{
				(bones[leg_upper_L].Pos.x + bones[leg_upper_R].Pos.x) * 0.5f,
				(bones[leg_upper_L].Pos.y + bones[leg_upper_R].Pos.y) * 0.5f,
				(bones[leg_upper_L].Pos.z + bones[leg_upper_R].Pos.z) * 0.5f
			};
			hasWaist = true;
		}
		else if (ok(spine_2)) {
			waistW = Vec3{ bones[spine_2].Pos.x, bones[spine_2].Pos.y, bones[spine_2].Pos.z - 8.f };
			hasWaist = true;
		}
		else if (pawn.feetValid) {
			waistW = Vec3{ pawn.feetPos.x, pawn.feetPos.y, pawn.feetPos.z + 36.f };
			hasWaist = true;
		}

		auto resolveHip = [&](int upperIdx, float sign, Vec3& outW, Vec2& outS) -> bool {
			if (ok(upperIdx)) {
				outW = bones[upperIdx].Pos;
				outS = bones[upperIdx].ScreenPos;
				return true;
			}
			if (hasWaist) {
				outW = Vec3{ waistW.x + sideDir.x * 5.0f * sign, waistW.y + sideDir.y * 5.0f * sign, waistW.z - 1.5f };
				return WorldToScreen(outW, outS, viewMatrix.VMatrix);
			}
			return false;
		};

		Vec3 hipLW{}, hipRW{};
		Vec2 hipLS{}, hipRS{};
		const bool hasHipL = resolveHip(leg_upper_L, -1.f, hipLW, hipLS);
		const bool hasHipR = resolveHip(leg_upper_R, 1.f, hipRW, hipRS);


		auto renderLeg = [&](bool hasHip, const Vec3& hipW, const Vec2& hipS, int lowerIdx, int ankleIdx, float sign) {
			if (!hasHip)
				return;

			Vec3 kneeW{}, footW{};
			Vec2 kneeS{}, footS{};
			bool hasKnee = false;
			bool hasFoot = false;

			if (ok(lowerIdx) && dist3(hipW, bones[lowerIdx].Pos) <= 50.f) {
				kneeW = bones[lowerIdx].Pos;
				kneeS = bones[lowerIdx].ScreenPos;
				hasKnee = true;
			}
			if (hasKnee && ok(ankleIdx) && dist3(kneeW, bones[ankleIdx].Pos) <= 50.f) {
				footW = bones[ankleIdx].Pos;
				footS = bones[ankleIdx].ScreenPos;
				hasFoot = true;
			}

			if (!hasKnee && pawn.feetValid) {
				const Vec3 baseFoot{
					pawn.feetPos.x + sideDir.x * 5.0f * sign,
					pawn.feetPos.y + sideDir.y * 5.0f * sign,
					pawn.feetPos.z + 2.5f
				};
				kneeW = Vec3{ (hipW.x + baseFoot.x) * 0.5f, (hipW.y + baseFoot.y) * 0.5f, (hipW.z + baseFoot.z) * 0.5f };
				hasKnee = WorldToScreen(kneeW, kneeS, viewMatrix.VMatrix);
				if (!hasFoot) {
					footW = baseFoot;
					hasFoot = WorldToScreen(footW, footS, viewMatrix.VMatrix);
				}
			}
			else if (hasKnee && !hasFoot && pawn.feetValid) {
				footW = Vec3{
					kneeW.x * 0.35f + (pawn.feetPos.x + sideDir.x * 5.0f * sign) * 0.65f,
					kneeW.y * 0.35f + (pawn.feetPos.y + sideDir.y * 5.0f * sign) * 0.65f,
					pawn.feetPos.z + 2.5f
				};
				hasFoot = WorldToScreen(footW, footS, viewMatrix.VMatrix);
			}

			if (hasKnee && hasFoot) {
				DrawConnectedLimbStyled(draw, hipS, kneeS, footS,
					3.6f * pxPerUnit, 2.8f * pxPerUnit, 2.1f * pxPerUnit, pal, true);
			}
			else if (hasKnee) {
				DrawSingleLimbStyled(draw, hipS, kneeS, 3.6f * pxPerUnit, 2.8f * pxPerUnit, pal);
			}
			else if (hasFoot) {
				DrawSingleLimbStyled(draw, hipS, footS, 3.4f * pxPerUnit, 2.2f * pxPerUnit, pal);
			}
		};

		renderLeg(hasHipL, hipLW, hipLS, leg_lower_L, ankle_L, -1.f);
		renderLeg(hasHipR, hipRW, hipRS, leg_lower_R, ankle_R, 1.f);


		if (ok(arm_upper_L) && ok(arm_upper_R) && hasHipL && hasHipR &&
			dist3(bones[arm_upper_L].Pos, hipLW) <= 55.f &&
			dist3(bones[arm_upper_R].Pos, hipRW) <= 55.f) {
			const ImVec2 sL(bones[arm_upper_L].ScreenPos.x, bones[arm_upper_L].ScreenPos.y);
			const ImVec2 sR(bones[arm_upper_R].ScreenPos.x, bones[arm_upper_R].ScreenPos.y);
			const ImVec2 hR(hipRS.x, hipRS.y);
			const ImVec2 hL(hipLS.x, hipLS.y);

			const float shPad = 2.8f * pxPerUnit;
			const float hipPad = 2.2f * pxPerUnit;
			float sx = sR.x - sL.x, sy = sR.y - sL.y;
			const float slen = std::hypot(sx, sy);
			if (slen > 1.f) { sx /= slen; sy /= slen; } else { sx = 1.f; sy = 0.f; }
			float hx = hR.x - hL.x, hy = hR.y - hL.y;
			const float hlen = std::hypot(hx, hy);
			if (hlen > 1.f) { hx /= hlen; hy /= hlen; } else { hx = sx; hy = sy; }

			ImVec2 poly[5];
			int count = 0;
			poly[count++] = ImVec2(sL.x - sx * shPad, sL.y - sy * shPad);
			if (ok(neck_0))
				poly[count++] = ImVec2(bones[neck_0].ScreenPos.x, bones[neck_0].ScreenPos.y);
			poly[count++] = ImVec2(sR.x + sx * shPad, sR.y + sy * shPad);
			poly[count++] = ImVec2(hR.x + hx * hipPad, hR.y + hy * hipPad);
			poly[count++] = ImVec2(hL.x - hx * hipPad, hL.y - hy * hipPad);

			if (pal.style == 0) {
				draw->AddPolyline(poly, count, pal.glowOuter, ImDrawFlags_Closed, 5.2f);
				draw->AddPolyline(poly, count, pal.glowInner, ImDrawFlags_Closed, 2.8f);
			}
			draw->AddConvexPolyFilled(poly, count, pal.fill);


			if (pal.style == 0 || pal.style == 1) {
				ImVec2 center(0.f, 0.f);
				for (int i = 0; i < count; ++i) {
					center.x += poly[i].x;
					center.y += poly[i].y;
				}
				center.x /= static_cast<float>(count);
				center.y /= static_cast<float>(count);
				ImVec2 inner[5];
				const float shrink = pal.style == 0 ? 0.56f : 0.44f;
				for (int i = 0; i < count; ++i) {
					inner[i] = ImVec2(
						center.x + (poly[i].x - center.x) * shrink,
						center.y + (poly[i].y - center.y) * shrink);
				}
				draw->AddConvexPolyFilled(inner, count, pal.coreHighlight);
			}
			else if (pal.style == 2 && count >= 4) {

				draw->AddLine(poly[0], poly[count - 2], pal.wireGrid, 1.0f);
				draw->AddLine(poly[count - 3], poly[count - 1], pal.wireGrid, 1.0f);
				if (ok(spine_1) && ok(spine_2))
					draw->AddLine(bones[spine_1].ScreenPos, bones[spine_2].ScreenPos, pal.wireGrid, 1.1f);
			}

			draw->AddPolyline(poly, count, pal.outline, ImDrawFlags_Closed, pal.style == 1 ? 1.7f : 1.4f);
		}
		else if (ok(neck_0) && ok(spine_2)) {
			DrawSingleLimbStyled(draw, bones[neck_0].ScreenPos, bones[spine_2].ScreenPos,
				5.0f * pxPerUnit, 5.2f * pxPerUnit, pal);
		}


		auto renderArm = [&](int upperIdx, int lowerIdx, int handIdx) {
			if (!ok(upperIdx) || !ok(lowerIdx))
				return;
			if (dist3(bones[upperIdx].Pos, bones[lowerIdx].Pos) > 40.f)
				return;
			if (ok(handIdx) && dist3(bones[lowerIdx].Pos, bones[handIdx].Pos) <= 38.f) {
				DrawConnectedLimbStyled(draw, bones[upperIdx].ScreenPos, bones[lowerIdx].ScreenPos, bones[handIdx].ScreenPos,
					2.8f * pxPerUnit, 2.3f * pxPerUnit, 1.8f * pxPerUnit, pal, true);
			}
			else {
				DrawSingleLimbStyled(draw, bones[upperIdx].ScreenPos, bones[lowerIdx].ScreenPos,
					2.8f * pxPerUnit, 2.3f * pxPerUnit, pal);
			}
		};
		renderArm(arm_upper_L, arm_lower_L, hand_L);
		renderArm(arm_upper_R, arm_lower_R, hand_R);


		if (ok(head)) {
			const float headR = std::max(4.5f * pxPerUnit, 2.5f);
			const ImVec2 hPos(bones[head].ScreenPos.x, bones[head].ScreenPos.y);
			if (pal.style == 0) {
				draw->AddCircle(hPos, headR + 2.2f, pal.glowOuter, 24, 3.6f);
				draw->AddCircle(hPos, headR + 0.8f, pal.glowInner, 24, 2.0f);
			}
			draw->AddCircleFilled(hPos, headR, pal.fill, 24);
			if (pal.style == 0 || pal.style == 1) {

				const ImVec2 specPos(hPos.x - headR * 0.25f, hPos.y - headR * 0.28f);
				draw->AddCircleFilled(specPos, std::max(headR * 0.42f, 1.2f), pal.coreHighlight, 16);
			}
			else if (pal.style == 2) {
				draw->AddLine(ImVec2(hPos.x - headR, hPos.y), ImVec2(hPos.x + headR, hPos.y), pal.wireGrid, 1.0f);
				draw->AddLine(ImVec2(hPos.x, hPos.y - headR), ImVec2(hPos.x, hPos.y + headR), pal.wireGrid, 1.0f);
			}
			draw->AddCircle(hPos, headR, pal.outline, 24, pal.style == 1 ? 1.8f : 1.5f);
		}
	}

	float ComputePixelsPerUnit(const Matrix& viewMatrix, const Vec3& worldPos) {
		Vec2 p0{}, p1{};
		if (!WorldToScreen(worldPos, p0, viewMatrix.VMatrix))
			return 0.f;
		const Vec3 upPos{ worldPos.x, worldPos.y, worldPos.z + 10.f };
		if (!WorldToScreen(upPos, p1, viewMatrix.VMatrix))
			return 0.f;
		const float px = std::hypot(p1.x - p0.x, p1.y - p0.y) / 10.f;
		if (!std::isfinite(px) || px <= 0.01f)
			return 0.f;
		return std::clamp(px, 0.06f, 6.5f);
	}

	uint8_t ClassifyWorldEntity(const char* name, char outLabel[24]) {
		outLabel[0] = '\0';
		if (name == nullptr || name[0] == '\0')
			return 0;
		if (std::strcmp(name, "planted_c4") == 0 || std::strcmp(name, "c4_planted") == 0) {
			std::snprintf(outLabel, 24, "C4 [PLANTED]");
			return 3;
		}
		if (std::strcmp(name, "weapon_c4") == 0) {
			std::snprintf(outLabel, 24, "C4");
			return 2;
		}
		if (std::strncmp(name, "weapon_", 7) == 0) {
			std::snprintf(outLabel, 24, "%s", name + 7);
			return 1;
		}
		return 0;
	}

	bool ReadEntityWorldPos(uintptr_t entity, Vec3& outPos) {
		const auto& f = offsets.fields;
		if (entity == 0)
			return false;
		if (f.gameSceneNode != 0 && f.sceneNodeAbsOrigin != 0) {
			const uintptr_t node = mem.Read<uintptr_t>(entity + f.gameSceneNode);
			if (node != 0) {
				const Vec3 pos = mem.Read<Vec3>(node + f.sceneNodeAbsOrigin);
				if (IsFiniteVec3(pos) && (pos.x != 0.f || pos.y != 0.f || pos.z != 0.f)) {
					outPos = pos;
					return true;
				}
			}
		}
		if (f.oldOrigin != 0) {
			const Vec3 pos = mem.Read<Vec3>(entity + f.oldOrigin);
			if (IsFiniteVec3(pos) && (pos.x != 0.f || pos.y != 0.f || pos.z != 0.f)) {
				outPos = pos;
				return true;
			}
		}
		return false;
	}

	void ScanChamsWorldEntities() {
		const auto& f = offsets.fields;
		if (offsets.entityList == 0 || f.entityIdentity == 0 || f.designerName == 0)
			return;
		for (uint32_t index = 1; index < 2048 && g_chamsWorldCount < kMaxChamsWorld; ++index) {
			bool cached = false;
			for (size_t c = 0; c < g_chamsWorldCount; ++c) {
				if (g_chamsWorld[c].index == static_cast<int>(index)) {
					cached = true;
					break;
				}
			}
			if (cached)
				continue;
			const uintptr_t entity = offsets.getEntityByIndex(index);
			if (entity == 0)
				continue;
			const uintptr_t identity = EntityIdentity(entity);
			if (identity == 0)
				continue;
			const uintptr_t namePtr = mem.Read<uintptr_t>(identity + f.designerName);
			if (namePtr == 0)
				continue;
			char name[32]{};
			if (!mem.ReadRaw(namePtr, name, sizeof(name) - 1))
				continue;
			name[sizeof(name) - 1] = '\0';
			char label[24]{};
			const uint8_t kind = ClassifyWorldEntity(name, label);
			if (kind == 0)
				continue;
			ChamsWorldEntry& slot = g_chamsWorld[g_chamsWorldCount++];
			slot.entity = entity;
			slot.identity = identity;
			slot.index = static_cast<int>(index);
			slot.kind = kind;
			std::memcpy(slot.label, label, sizeof(slot.label));
		}
	}
}

void beginChamsFrame() {
	if (!menu::bEnableChams) {
		if (g_tintedCount > 0)
			ClearAllEntityTints();
		g_chamsWorldCount = 0;
		return;
	}
	++g_chamsStamp;
}

bool drawPlayerChams(const Matrix& viewMatrix, const game::CSplayerPawn& pawn, bool isTeammate, bool isVisible) {
	if (!menu::bEnableChams)
		return false;

	const bool want = menu::chamsPlayersMode == 2 ||
		(menu::chamsPlayersMode == 0 && !isTeammate) ||
		(menu::chamsPlayersMode == 1 && isTeammate);
	if (!want)
		return false;

	const ImVec4 baseColor = isTeammate
		? (isVisible ? options::chamsColorTeam : options::chamsColorTeamOccluded)
		: (isVisible ? options::chamsColorEnemy : options::chamsColorEnemyOccluded);


	ApplyEntityTint(pawn.pawn, baseColor);

	const auto& bones = pawn.BonePosList;
	if (bones.size() <= static_cast<size_t>(ankle_R))
		return false;


	Vec3 refWorld{};
	if (GetBoneWorld(pawn, spine_1, refWorld) || GetBoneWorld(pawn, head, refWorld) || GetBoneWorld(pawn, pelvis, refWorld)) {
		const Vec3 anchorWorld = pawn.feetValid
			? Vec3{ pawn.feetPos.x, pawn.feetPos.y, pawn.feetPos.z + 36.f }
			: refWorld;
		const float pxPerUnit = ComputePixelsPerUnit(viewMatrix, anchorWorld);
		if (pxPerUnit <= 0.f)
			return false;

		ImDrawList* draw = BgDrawList();
		const int style = std::clamp(menu::chamsStyle, 0, 3);
		const float r = std::clamp(baseColor.x, 0.f, 1.f);
		const float g = std::clamp(baseColor.y, 0.f, 1.f);
		const float b = std::clamp(baseColor.z, 0.f, 1.f);
		const float baseAlpha = std::clamp(baseColor.w, 0.15f, 1.0f);

		auto col = [](float cr, float cg, float cb, float ca) -> ImU32 {
			return IM_COL32(
				static_cast<int>(std::clamp(cr, 0.f, 1.f) * 255.f),
				static_cast<int>(std::clamp(cg, 0.f, 1.f) * 255.f),
				static_cast<int>(std::clamp(cb, 0.f, 1.f) * 255.f),
				static_cast<int>(std::clamp(ca, 0.f, 1.f) * 255.f));
		};

		ChamsPalette pal{};
		pal.style = style;
		if (style == 0) {

			pal.fill = col(r * 0.85f, g * 0.85f, b * 0.85f, baseAlpha * 0.72f);
			pal.coreHighlight = col(r * 0.55f + 0.45f, g * 0.55f + 0.45f, b * 0.55f + 0.45f, baseAlpha * 0.55f);
			pal.outline = col(r * 0.45f + 0.55f, g * 0.45f + 0.55f, b * 0.45f + 0.55f, std::min(baseAlpha + 0.38f, 0.98f));
			pal.glowInner = col(r, g, b, baseAlpha * 0.42f);
			pal.glowOuter = col(r, g, b, baseAlpha * 0.18f);
		}
		else if (style == 1) {

			pal.fill = col(r * 0.9f + 0.1f, g * 0.9f + 0.1f, b * 0.9f + 0.1f, baseAlpha * 0.38f);
			pal.coreHighlight = col(1.f, 1.f, 1.f, baseAlpha * 0.28f);
			pal.outline = col(r * 0.35f + 0.65f, g * 0.35f + 0.65f, b * 0.35f + 0.65f, std::min(baseAlpha + 0.42f, 0.98f));
		}
		else if (style == 2) {

			pal.fill = col(r, g, b, baseAlpha * 0.16f);
			pal.wireGrid = col(r * 0.7f + 0.3f, g * 0.7f + 0.3f, b * 0.7f + 0.3f, std::min(baseAlpha + 0.15f, 0.85f));
			pal.outline = col(r * 0.4f + 0.6f, g * 0.4f + 0.6f, b * 0.4f + 0.6f, std::min(baseAlpha + 0.38f, 0.98f));
		}
		else {

			pal.fill = col(r, g, b, baseAlpha);
			pal.outline = col(r * 0.65f + 0.35f, g * 0.65f + 0.35f, b * 0.65f + 0.35f, std::min(baseAlpha + 0.28f, 0.92f));
		}

		DrawCleanChamsModel(draw, viewMatrix, pawn, anchorWorld, pxPerUnit, pal);
		return true;
	}
	return false;
}

void endChamsFrame(const Matrix& viewMatrix) {
	if (!menu::bEnableChams)
		return;

	const bool wantWorld = menu::bChamsWeapons || menu::bChamsBomb;
	const auto now = std::chrono::steady_clock::now();
	if (wantWorld) {
		for (size_t i = 0; i < g_chamsWorldCount; ) {
			const ChamsWorldEntry entry = g_chamsWorld[i];
			const uintptr_t identity = EntityIdentity(entry.entity);
			if (identity == 0 || identity != entry.identity) {
				g_chamsWorld[i] = g_chamsWorld[g_chamsWorldCount - 1];
				g_chamsWorld[g_chamsWorldCount - 1] = ChamsWorldEntry{};
				--g_chamsWorldCount;
				continue;
			}
			++i;
		}
		if (now - g_chamsLastScan >= std::chrono::milliseconds(600)) {
			g_chamsLastScan = now;
			ScanChamsWorldEntities();
		}

		ImDrawList* draw = BgDrawList();
		ImFont* font = ImGui::GetFont();
		const auto& f = offsets.fields;

		for (size_t i = 0; i < g_chamsWorldCount; ++i) {
			const ChamsWorldEntry& entry = g_chamsWorld[i];
			const bool isWeapon = (entry.kind == 1 && menu::bChamsWeapons);
			const bool isPlantedBomb = (entry.kind == 3 && menu::bChamsBomb);
			const bool isBomb = ((entry.kind == 2 || entry.kind == 3) && menu::bChamsBomb);
			if (!isWeapon && !isBomb)
				continue;


			if (!isPlantedBomb && f.ownerEntity != 0) {
				const uint32_t owner = mem.Read<uint32_t>(entry.entity + f.ownerEntity);
				if (owner != 0 && owner != 0xFFFFFFFFu)
					continue;
			}

			const ImVec4 color = isBomb ? options::chamsColorBomb : options::chamsColorWeapon;
			ApplyEntityTint(entry.entity, color);

			Vec3 worldPos{};
			Vec2 screenPos{};
			if (!ReadEntityWorldPos(entry.entity, worldPos) || !WorldToScreen(worldPos, screenPos, viewMatrix.VMatrix))
				continue;

			const ImU32 fillCol = ImGui::ColorConvertFloat4ToU32(color);
			const ImU32 outlineCol = IM_COL32(15, 17, 23, 220);
			if (isBomb) {
				const float px = ComputePixelsPerUnit(viewMatrix, worldPos);
				const float boxW = std::clamp(px * 10.f, 10.f, 26.f);
				const float boxH = std::clamp(px * 7.f, 8.f, 20.f);
				const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 6.f);
				const ImU32 glowCol = IM_COL32(
					static_cast<int>(std::clamp(color.x, 0.f, 1.f) * 255.f),
					static_cast<int>(std::clamp(color.y, 0.f, 1.f) * 255.f),
					static_cast<int>(std::clamp(color.z, 0.f, 1.f) * 255.f),
					static_cast<int>((0.25f + 0.25f * pulse) * 255.f));
				const ImVec2 bMin(screenPos.x - boxW, screenPos.y - boxH);
				const ImVec2 bMax(screenPos.x + boxW, screenPos.y + boxH);
				draw->AddRectFilled(ImVec2(bMin.x - 4.f, bMin.y - 4.f), ImVec2(bMax.x + 4.f, bMax.y + 4.f), glowCol, 5.f);
				draw->AddRectFilled(bMin, bMax, fillCol, 3.f);
				draw->AddRect(bMin, bMax, outlineCol, 3.f, 0, 1.8f);
				if (isPlantedBomb)
					draw->AddCircle(screenPos, std::max(boxW, boxH) + 4.f + 5.f * pulse, fillCol, 24, 1.8f);
				if (entry.label[0] != '\0') {
					const float fs = 14.f;
					const ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.f, entry.label);
					const ImVec2 tp(screenPos.x - ts.x * 0.5f, bMax.y + 4.f);
					draw->AddText(font, fs, ImVec2(tp.x + 1.f, tp.y + 1.f), outlineCol, entry.label);
					draw->AddText(font, fs, tp, fillCol, entry.label);
				}
			}
			else {
				const float r = 4.5f;
				draw->AddQuadFilled(
					ImVec2(screenPos.x, screenPos.y - r),
					ImVec2(screenPos.x + r, screenPos.y),
					ImVec2(screenPos.x, screenPos.y + r),
					ImVec2(screenPos.x - r, screenPos.y),
					fillCol);
				draw->AddQuad(
					ImVec2(screenPos.x, screenPos.y - r),
					ImVec2(screenPos.x + r, screenPos.y),
					ImVec2(screenPos.x, screenPos.y + r),
					ImVec2(screenPos.x - r, screenPos.y),
					outlineCol, 1.5f);

				if (entry.label[0] != '\0') {
					const float fs = 12.f;
					const ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0.f, entry.label);
					const ImVec2 tp(screenPos.x - ts.x * 0.5f, screenPos.y + r + 2.f);
					draw->AddText(font, fs, ImVec2(tp.x + 1.f, tp.y + 1.f), outlineCol, entry.label);
					draw->AddText(font, fs, tp, fillCol, entry.label);
				}
			}
		}
	}
	else {
		g_chamsWorldCount = 0;
	}

	SweepEntityTints();
}

void stopChamsWorker() {
	ClearAllEntityTints();
	g_chamsWorldCount = 0;
}

void drawLines(Vec2& end, ImColor color) {
	const ImVec2 bottomCenter(offsets.windowWidth * 0.5f, static_cast<float>(offsets.windowHeight));
	BgDrawList()->AddLine(bottomCenter, end, color, 2.f);
}

void drawBox2D(Vec2& coordsHead, Vec2& coordsFeet, ImColor colorFill, ImColor colorLines) {
	const float boxHeight = coordsFeet.y - coordsHead.y;
	if (!std::isfinite(boxHeight) || boxHeight <= 1.f)
		return;



	const float screenH = static_cast<float>(offsets.windowHeight);
	const float widthHeight = std::min(boxHeight, screenH * 1.5f);
	const float boxWidth = widthHeight / 4.5f;
	const ImVec2 startPos(coordsHead.x - boxWidth, coordsHead.y);
	const ImVec2 endPos(coordsHead.x + boxWidth, coordsFeet.y);

	ImDrawList* drawList = BgDrawList();
	drawList->PushClipRect(ImVec2(0.f, 0.f), ImVec2(static_cast<float>(offsets.windowWidth), screenH), false);
	if (menu::bEnableBox2DFill)
		drawList->AddRectFilled(startPos, endPos, colorFill, options::box2DRounding);
	if (menu::bEnableBox2DLines)
		drawList->AddRect(startPos, endPos, colorLines, options::box2DRounding, 0, 1.4f);
	drawList->PopClipRect();
}

void drawBox3D(const Matrix& viewMatrix, Vec3& entityLocationFeet, Vec3& entityLocationHead, ImColor colorLines) {
	if (!IsFiniteVec3(entityLocationFeet) || !IsFiniteVec3(entityLocationHead))
		return;
	const float h = entityLocationHead.z - entityLocationFeet.z;
	if (h <= 1.f || h > 400.f)
		return;
	const float w = h / 3.5f;

	const float cx = (entityLocationHead.x + entityLocationFeet.x) / 2.0f;
	const float cy = (entityLocationHead.y + entityLocationFeet.y) / 2.0f;
	const float cz = (entityLocationHead.z + entityLocationFeet.z) / 2.0f;

	const Vec3 vertices[8] = {
		{cx - w / 2, cy - w / 2, cz - h / 2},
		{cx + w / 2, cy - w / 2, cz - h / 2},
		{cx + w / 2, cy + w / 2, cz - h / 2},
		{cx - w / 2, cy + w / 2, cz - h / 2},
		{cx - w / 2, cy - w / 2, cz + h / 2},
		{cx + w / 2, cy - w / 2, cz + h / 2},
		{cx + w / 2, cy + w / 2, cz + h / 2},
		{cx - w / 2, cy + w / 2, cz + h / 2}
	};

	Vec2 screenCoord3DParts[8];
	for (int i = 0; i < 8; ++i) {
		if (!WorldToScreen(vertices[i], screenCoord3DParts[i], viewMatrix.VMatrix))
			return;
	}

	const Vec2 tempLines[4] = {
		screenCoord3DParts[4] - screenCoord3DParts[0],
		screenCoord3DParts[5] - screenCoord3DParts[1],
		screenCoord3DParts[6] - screenCoord3DParts[2],
		screenCoord3DParts[7] - screenCoord3DParts[3],
	};


	static float counter = 0.f;
	constexpr float speed = 0.01f;
	counter += speed;

	float sineValue = (std::sin(counter) + 1.f) / 2.f;
	sineValue = sineValue * sineValue * (10.f - 2.f * sineValue);
	sineValue = sineValue * 8.f + 1.f;

	ImDrawList* drawList = BgDrawList();


	drawList->AddLine(screenCoord3DParts[0], screenCoord3DParts[1], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[1], screenCoord3DParts[2], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[2], screenCoord3DParts[3], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[3], screenCoord3DParts[0], colorLines, 2.5f);


	drawList->AddLine(screenCoord3DParts[4], screenCoord3DParts[5], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[5], screenCoord3DParts[6], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[6], screenCoord3DParts[7], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[7], screenCoord3DParts[4], colorLines, 2.5f);


	drawList->AddLine(screenCoord3DParts[0], screenCoord3DParts[4], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[1], screenCoord3DParts[5], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[2], screenCoord3DParts[6], colorLines, 2.5f);
	drawList->AddLine(screenCoord3DParts[3], screenCoord3DParts[7], colorLines, 2.5f);

	if (menu::bEnableBox3DAnim) {
		drawList->AddLine(screenCoord3DParts[4] - tempLines[0] / sineValue, screenCoord3DParts[5] - tempLines[1] / sineValue, colorLines, 2.5f);
		drawList->AddLine(screenCoord3DParts[5] - tempLines[1] / sineValue, screenCoord3DParts[6] - tempLines[2] / sineValue, colorLines, 2.5f);
		drawList->AddLine(screenCoord3DParts[6] - tempLines[2] / sineValue, screenCoord3DParts[7] - tempLines[3] / sineValue, colorLines, 2.5f);
		drawList->AddLine(screenCoord3DParts[7] - tempLines[3] / sineValue, screenCoord3DParts[4] - tempLines[0] / sineValue, colorLines, 2.5f);
	}
}

void drawViewDirection(Vec2& coordsHead, Vec2& entityViewAngles, Vec3& entityLocationHead, const Matrix& viewMatrix, ImColor color) {
	if (!IsFiniteVec2(coordsHead) || !IsFiniteVec2(entityViewAngles) || !IsFiniteVec3(entityLocationHead))
		return;
	constexpr float kPi = std::numbers::pi_v<float>;
	const float viewDistance = 40.0f;

	const float pitch = entityViewAngles.x * kPi / 180.f;
	const float yaw = entityViewAngles.y * kPi / 180.f;
	const float lineLength = std::cos(pitch) * viewDistance;

	Vec3 endPoint;
	endPoint.x = entityLocationHead.x + std::cos(yaw) * lineLength;
	endPoint.y = entityLocationHead.y + std::sin(yaw) * lineLength;
	endPoint.z = entityLocationHead.z - std::sin(pitch) * viewDistance;

	Vec2 screenCoordEnd;
	if (!WorldToScreen(endPoint, screenCoordEnd, viewMatrix.VMatrix))
		return;

	BgDrawList()->AddLine(coordsHead, screenCoordEnd, color, 2.0f);
}

void drawHealth(Vec2& coordsHead, Vec2& coordsFeet, int entityHealth) {
	const float boxHeight = coordsFeet.y - coordsHead.y;
	if (boxHeight <= 1.f)
		return;

	const float health = static_cast<float>(std::clamp(entityHealth, 0, 100)) / 100.0f;
	if (health <= 0.f)
		return;

	const float boxWidth = boxHeight / 4.4f;
	const float boxWidth2 = boxWidth * 1.07f;
	const float healthBarHeight = boxHeight * health;
	const float healthBarTopY = coordsFeet.y - healthBarHeight;

	const ImVec2 start(coordsHead.x + boxWidth, coordsFeet.y);
	const ImVec2 end(coordsHead.x + boxWidth2, healthBarTopY);

	BgDrawList()->AddRectFilled(start, end, kHealthColor, 0.f);
}

void drawName(Vec2& coordsHead, std::string& entityName) {
	ImFont* font = ImGui::GetFont();
	const float fontSize = ImGui::GetFontSize();

	const ImVec2 textSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.f, entityName.c_str());
	const ImVec2 centeredPos(coordsHead.x - textSize.x / 2.f, coordsHead.y - textSize.y / 3.f);

	BgDrawList()->AddText(font, fontSize, centeredPos, ImColor(255, 255, 255, 255), entityName.c_str());
}

void drawSkeleton(game::CSplayerPawn& entityPawn, ImColor colorSkeleton) {
	const auto& bones = entityPawn.BonePosList;
	if (bones.size() <= static_cast<size_t>(ankle_R))
		return;

	const ImU32 color = colorSkeleton;
	DrawBoneLine(bones[head], bones[neck_0], color);
	DrawBoneLine(bones[neck_0], bones[arm_upper_L], color);
	DrawBoneLine(bones[neck_0], bones[arm_upper_R], color);
	DrawBoneLine(bones[neck_0], bones[spine_1], color);
	DrawBoneLine(bones[spine_1], bones[spine_2], color);
	DrawBoneLine(bones[arm_lower_L], bones[arm_upper_L], color);
	DrawBoneLine(bones[arm_lower_R], bones[arm_upper_R], color);
	DrawBoneLine(bones[spine_2], bones[pelvis], color);
	DrawBoneLine(bones[pelvis], bones[leg_upper_L], color);
	DrawBoneLine(bones[pelvis], bones[leg_upper_R], color);
	DrawBoneLine(bones[arm_lower_L], bones[hand_L], color);
	DrawBoneLine(bones[arm_lower_R], bones[hand_R], color);
	DrawBoneLine(bones[leg_upper_L], bones[leg_lower_L], color);
	DrawBoneLine(bones[leg_upper_R], bones[leg_lower_R], color);
	DrawBoneLine(bones[leg_lower_R], bones[ankle_R], color);
	DrawBoneLine(bones[leg_lower_L], bones[ankle_L], color);
}

namespace {
	float Dist3D(const Vec3& a, const Vec3& b) {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		const float dz = a.z - b.z;
		return std::sqrt(dx * dx + dy * dy + dz * dz);
	}

	constexpr size_t kMaxCachedEntities = 64;
	EntityBoneCache g_entityCache[kMaxCachedEntities]{};
	size_t g_cacheCount = 0;

	EntityBoneCache* FindCache(uintptr_t pawn) {
		for (size_t i = 0; i < g_cacheCount; ++i) {
			if (g_entityCache[i].pawn == pawn)
				return &g_entityCache[i];
		}
		if (g_cacheCount < kMaxCachedEntities) {
			EntityBoneCache& c = g_entityCache[g_cacheCount++];
			c.pawn = pawn;
			c.valid = false;
			return &c;
		}
		return nullptr;
	}

	void EvictStaleCache(uintptr_t currentPawn) {
		for (size_t i = 0; i < g_cacheCount; ) {

			if (g_entityCache[i].pawn != 0 && g_entityCache[i].pawn != currentPawn) {

				g_entityCache[i].valid = false;
			}
			if (!g_entityCache[i].valid && g_entityCache[i].pawn == currentPawn) {

				++i;
				continue;
			}
			if (!g_entityCache[i].valid) {
				g_entityCache[i] = g_entityCache[g_cacheCount - 1];
				g_entityCache[g_cacheCount - 1] = EntityBoneCache{};
				--g_cacheCount;
				continue;
			}
			++i;
		}
	}
}

bool ShouldRenderEntity(const game::CSplayerPawn& pawn, const Vec3& localEye, float maxDistance) {
	if (pawn.pawn == 0)
		return false;
	if (pawn.playerHealth <= 0)
		return false;
	const float dist = Dist3D(localEye, pawn.feetPos);
	if (dist > maxDistance)
		return false;
	return true;
}

bool UpdateBonesCached(game::CSplayerPawn& pawn, const Matrix& viewMatrix, EntityBoneCache& cache) {
	const auto now = std::chrono::steady_clock::now();
	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - cache.lastUpdate).count();


	const float dist = Dist3D(pawn.feetPos, Vec3{ 0.f, 0.f, 0.f });
	const int interval = (dist > 1000.f) ? 60 : (dist > 500.f) ? 32 : 16;

	if (cache.valid && elapsedMs < interval)
		return true;

	cache.lastUpdate = now;
	cache.updateIntervalMs = interval;


	bool result = pawn.updateBones(viewMatrix);
	if (result) {
		cache.bones = pawn.BonePosList;
		cache.valid = true;
	}
	return result;
}

void PreFilterEntities(std::vector<uintptr_t>& out, game::CSplayerPawn& localPawn) {
	out.clear();
	out.reserve(64);
	constexpr int kMaxEntities = 64;
	for (short i = 1; i < kMaxEntities; ++i) {
		game::CSplayerController controller;
		controller.num = i;
		if (controller.getController() == 0)
			continue;
		if (controller.controller == localPawn.pawn)
			continue;

		const uintptr_t pawn = controller.get_CSPlayerPawn();
		if (pawn == 0)
			continue;

		game::CSplayerPawn temp{};
		temp.pawn = pawn;
		temp.getPlayerHealth();
		if (temp.playerHealth <= 0)
			continue;

		temp.getTeamNum();
		if (temp.teamNum == localPawn.teamNum)
			continue;

		out.push_back(pawn);
	}
}
