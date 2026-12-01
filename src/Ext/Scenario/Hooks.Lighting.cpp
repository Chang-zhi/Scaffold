#include "Body.h"

#include <CellClass.h>
#include <OverlayTypeClass.h>
#include <Syringe.h>

namespace
{
	using Target = ScenarioExt::ExtraLightTarget;
	int OverlayExtraLight = 0;

	int GroundBrightness(const CellClass* cell)
	{
		return ScenarioExt::AdjustMapBrightness(Target::Ground, cell->Intensity_Terrain);
	}
}

// These MOVSX instructions leave flags unchanged. Replace just the load, not
// the surrounding drawing logic or the provider's tint and palette hooks.
DEFINE_HOOK_AGAIN(0x43D163, Building_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK_AGAIN(0x43D23A, Building_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK_AGAIN(0x43D644, Building_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK_AGAIN(0x43DF0B, Building_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK_AGAIN(0x43E2B4, Building_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK(0x43E3BF, Building_Draw_ExtraLightECX, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->ECX(ScenarioExt::AdjustMapBrightness(Target::Building, cell->Intensity_Normal));
	return R->Origin() + 7;
}

DEFINE_HOOK_AGAIN(0x43E324, Building_Draw_ExtraLightEDX, 0x7)
DEFINE_HOOK_AGAIN(0x43E57B, Building_Draw_ExtraLightEDX, 0x7)
DEFINE_HOOK(0x43E70D, Building_Draw_ExtraLightEDX, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->EDX(ScenarioExt::AdjustMapBrightness(Target::Building, cell->Intensity_Normal));
	return R->Origin() + 7;
}

DEFINE_HOOK(0x43F9BE, Building_Mark_ExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->EAX(ScenarioExt::AdjustMapBrightness(Target::Building, cell->Intensity_Normal));
	return 0x43F9C5;
}

// Apply the map offset after combining the cell light with artmd.ini ExtraLight.
DEFINE_HOOK_AGAIN(0x43D82B, Building_Draw_ArtExtraLight, 0x5)
DEFINE_HOOK_AGAIN(0x43D8AB, Building_Draw_ArtExtraLight, 0x5)
DEFINE_HOOK(0x43DA2F, Building_Draw_ArtExtraLight, 0x5)
{
	if (const int offset = ScenarioExt::GetMapExtraLight(Target::Building))
	{
		const int cellLight = R->ECX<int>();
		R->EAX(ScenarioExt::ApplyExtraLightOffset(cellLight + R->EAX<int>(), offset) - cellLight);
	}
	return 0;
}

DEFINE_HOOK(0x43D993, Building_Draw_BodyExtraLight, 0x5)
{
	R->EDX(ScenarioExt::AdjustMapBrightness(Target::Building, R->EDX<int>()));
	return 0;
}

DEFINE_HOOK(0x480180, Cell_Draw_ClearGroundExtraLight, 0x7)
{
	R->EAX(GroundBrightness(R->ECX<CellClass*>()));
	return 0x480187;
}

DEFINE_HOOK(0x480444, Cell_Draw_GroundExtraLight, 0x7)
{
	R->ECX(GroundBrightness(R->ESI<CellClass*>()));
	return 0x48044B;
}

// After Phobos' optional palette hook has selected the terrain brightness.
DEFINE_HOOK(0x71C2DC, Terrain_Draw_ExtraLight, 0x5)
{
	R->EBP(ScenarioExt::AdjustMapBrightness(Target::Terrain, R->EBP<int>()));
	return 0;
}

DEFINE_HOOK(0x71C44B, Terrain_DrawBehind_ExtraLight, 0x5)
{
	R->ESI(ScenarioExt::AdjustMapBrightness(Target::Terrain, R->ESI<int>()));
	return 0;
}

// Scope the SHP adjustment to DrawOverlay, including the Phobos wall branch
// which draws from its hook and bypasses the native call sites.
DEFINE_HOOK(0x47F6A0, Cell_DrawOverlay_BeginExtraLight, 0x6)
{
	OverlayExtraLight = ScenarioExt::GetMapExtraLight(Target::Overlay);
	if (OverlayExtraLight)
	{
		const int index = R->ECX<CellClass*>()->OverlayTypeIndex;
		const auto* type = OverlayTypeClass::Array.GetItemOrDefault(index);
		if (!type || type->Tiberium)
			OverlayExtraLight = 0;
	}
	return 0;
}

DEFINE_HOOK_AGAIN(0x47F843, Cell_DrawOverlay_EndExtraLight, 0x6)
DEFINE_HOOK(0x47FB86, Cell_DrawOverlay_EndExtraLight, 0x7)
{
	OverlayExtraLight = 0;
	return 0;
}

void ScenarioExt::ApplyOverlayExtraLightToShape(REGISTERS* R)
{
	if (OverlayExtraLight)
	{
		// CC_Draw_Shape's fastcall brightness argument, including the return address.
		auto& brightness = R->ref_Stack<int>(0x24);
		brightness = ApplyExtraLightOffset(brightness, OverlayExtraLight);
	}
}

DEFINE_HOOK(0x5FDB68, Overlay_Draw_BehindExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->ECX(ScenarioExt::AdjustMapBrightness(Target::Overlay, cell->Intensity_Terrain));
	return 0x5FDB6F;
}

DEFINE_HOOK(0x5FDC7A, Overlay_Draw_ExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->ECX(ScenarioExt::AdjustMapBrightness(Target::Overlay, cell->Intensity_Terrain));
	return 0x5FDC81;
}

DEFINE_HOOK(0x74D596, Veinhole_Draw_ExtraLight, 0x5)
{
	R->EDX(ScenarioExt::AdjustMapBrightness(Target::Overlay, R->EDX<int>()));
	return 0;
}

DEFINE_HOOK(0x6B5682, Smudge_Draw_ExtraLight, 0x5)
{
	R->EAX(ScenarioExt::AdjustMapBrightness(Target::Smudge, R->EAX<int>()));
	return 0;
}

// Only the branches sourcing a cell or sampled light reach these sites.
DEFINE_HOOK_AGAIN(0x423177, Animation_Draw_ExtraLightECX, 0x7)
DEFINE_HOOK(0x42334D, Animation_Draw_ExtraLightECX, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	const int brightness = R->Origin() == 0x423177 ? cell->Intensity_Terrain : cell->Intensity_Normal;
	R->ECX(ScenarioExt::AdjustMapBrightness(Target::Animation, brightness));
	return R->Origin() + 7;
}

DEFINE_HOOK(0x423293, Animation_Draw_TerrainExtraLight, 0x7)
{
	const auto* cell = R->EDI<CellClass*>();
	R->EDX(ScenarioExt::AdjustMapBrightness(Target::Animation, cell->Intensity_Terrain));
	return 0x42329A;
}

DEFINE_HOOK(0x4232C5, Animation_Draw_SampledExtraLight, 0x9)
{
	R->Stack(0x38, ScenarioExt::AdjustMapBrightness(Target::Animation, R->EAX<int>()));
	return 0x423358;
}

DEFINE_HOOK(0x749E38, VoxelAnimation_Draw_ExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->EAX(ScenarioExt::AdjustMapBrightness(Target::Animation, cell->Intensity_Normal));
	return 0x749E3F;
}

// Fog-of-war snapshots have separate SHP paths from live objects.
DEFINE_HOOK(0x4D1EA4, FoggedBuilding_Draw_ExtraLight, 0x6)
{
	if (const int offset = ScenarioExt::GetMapExtraLight(Target::Building))
	{
		const int artLight = R->EDX<int>();
		R->EBP(ScenarioExt::ApplyExtraLightOffset(R->EBP<int>() + artLight, offset) - artLight);
	}
	return 0;
}

DEFINE_HOOK(0x4D2139, FoggedAnimation_Draw_ExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->EAX(ScenarioExt::AdjustMapBrightness(Target::Animation, cell->Intensity_Normal));
	return 0x4D2140;
}

DEFINE_HOOK(0x4D1BCE, FoggedTerrain_Draw_ExtraLight, 0x7)
{
	const auto* cell = R->EBP<CellClass*>();
	R->EDX(ScenarioExt::AdjustMapBrightness(Target::Terrain, cell->Intensity_Terrain));
	return 0x4D1BD5;
}

DEFINE_HOOK(0x4D22D1, FoggedSmudge_Draw_ExtraLight, 0x7)
{
	const auto* cell = R->EAX<CellClass*>();
	R->EAX(ScenarioExt::AdjustMapBrightness(Target::Smudge, cell->Intensity_Terrain));
	return 0x4D22D8;
}
