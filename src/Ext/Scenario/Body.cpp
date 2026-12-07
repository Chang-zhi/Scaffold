#include "Body.h"
#include <MapClass.h>
#include <RulesClass.h>
#include <Utilities/Savegame.h>
#include <Utilities/SavegameDef.h>

#include <Windows.h>

#include <algorithm>
#include <cstddef>
#include <utility>

namespace
{
	constexpr std::array ExtraLightFields {
		&RulesClass::ExtraUnitLight,
		&RulesClass::ExtraInfantryLight,
		&RulesClass::ExtraAircraftLight,
	};
	constexpr auto AllExtraLightFields = (1u << ExtraLightFields.size()) - 1u;
	constexpr int MaxExtraLight = 2000;

	constexpr size_t MapExtraLightIndex(ScenarioExt::ExtraLightTarget target)
	{
		return static_cast<size_t>(target) - static_cast<size_t>(ScenarioExt::ExtraLightTarget::Building);
	}

	static_assert(offsetof(RulesClass, ExtraUnitLight) == 0x17D4);
	static_assert(offsetof(RulesClass, ExtraInfantryLight) == 0x17D8);
	static_assert(offsetof(RulesClass, ExtraAircraftLight) == 0x17DC);
}

std::unique_ptr<ScenarioExt::ExtData> ScenarioExt::Data = nullptr;
IStream* ScenarioExt::g_pStm = nullptr;

void ScenarioExt::Allocate(ScenarioClass* pThis)
{
	Data = std::make_unique<ScenarioExt::ExtData>(pThis);
}

void ScenarioExt::Remove(ScenarioClass* pThis)
{
	Data = nullptr;
}

void ScenarioExt::Clear()
{
	if (Data)
		Data->RestoreExtraLight(ExtraLightTarget::All, false);

	if (ScenarioClass::Instance)
		Allocate(ScenarioClass::Instance);
}

bool ScenarioExt::ExtData::SetExtraLight(ExtraLightTarget target, int value)
{
	if (target < ExtraLightTarget::Vehicle || target > ExtraLightTarget::Smudge
		|| value < -MaxExtraLight || value > MaxExtraLight)
		return false;

	if (target >= ExtraLightTarget::Building)
	{
		auto& current = this->MapExtraLight[MapExtraLightIndex(target)];
		if (current != value)
		{
			current = value;
			MapClass::Instance.RedrawSidebar(2);
		}
		return true;
	}

	RulesClass* rules = RulesClass::Instance;
	if (!rules)
		return false;

	const auto index = static_cast<size_t>(target) - 1;
	auto& current = rules->*ExtraLightFields[index];
	if (current == value)
		return true;

	const auto bit = 1u << index;
	if (!(this->ExtraLightOverrideMask & bit))
	{
		this->OriginalExtraLight[index] = current;
		this->ExtraLightOverrideMask |= bit;
	}

	current = value;
	MapClass::Instance.RedrawSidebar(1);
	return true;
}

bool ScenarioExt::ExtData::RestoreExtraLight(ExtraLightTarget target, bool redraw)
{
	if (target < ExtraLightTarget::All || target > ExtraLightTarget::Smudge)
		return false;

	if (target >= ExtraLightTarget::Building)
	{
		auto& current = this->MapExtraLight[MapExtraLightIndex(target)];
		if (std::exchange(current, 0) && redraw)
			MapClass::Instance.RedrawSidebar(2);
		return true;
	}

	const auto targetMask = target == ExtraLightTarget::All
		? AllExtraLightFields : 1u << (static_cast<unsigned int>(target) - 1);
	const auto restoreMask = this->ExtraLightOverrideMask & targetMask;
	if (restoreMask)
	{
		RulesClass* rules = RulesClass::Instance;
		if (!rules)
			return false;

		for (size_t index = 0; index < ExtraLightFields.size(); ++index)
		{
			if (restoreMask & (1u << index))
				rules->*ExtraLightFields[index] = this->OriginalExtraLight[index];
		}
		this->ExtraLightOverrideMask &= ~restoreMask;
	}

	const bool restoreMap = target == ExtraLightTarget::All
		&& std::any_of(this->MapExtraLight.begin(), this->MapExtraLight.end(), [](int value) { return value != 0; });
	if (restoreMap)
		this->MapExtraLight.fill(0);

	if (redraw && (restoreMask || restoreMap))
		MapClass::Instance.RedrawSidebar(restoreMap ? 2 : 1);

	return true;
}

int ScenarioExt::ExtData::GetMapExtraLight(ExtraLightTarget target) const
{
	const auto index = MapExtraLightIndex(target);
	return index < this->MapExtraLight.size() ? this->MapExtraLight[index] : 0;
}

int ScenarioExt::GetMapExtraLight(ExtraLightTarget target)
{
	return Data ? Data->GetMapExtraLight(target) : 0;
}

int ScenarioExt::ApplyExtraLightOffset(int brightness, int offset)
{
	return offset ? std::clamp(brightness + offset, 0, MaxExtraLight) : brightness;
}

int ScenarioExt::AdjustMapBrightness(ExtraLightTarget target, int brightness)
{
	return ApplyExtraLightOffset(brightness, GetMapExtraLight(target));
}

// =============================
// load / save

template <typename T>
void ScenarioExt::ExtData::Serialize(T& Stm)
{
	Stm
		.Process(this->HasCustomBriefing)
		.Process(this->CustomBriefing)
		.Process(this->BlockLoadGame)
		.Process(this->BlockSaveGame)
		;
}

void ScenarioExt::ExtData::LoadFromStream(ScaffoldStreamReader& Stm)
{
	Extension<ScenarioClass>::LoadFromStream(Stm);
	this->Serialize(Stm);

	// Older scenario blocks end before the optional extra-light snapshot.
	this->ExtraLightOverrideMask = 0;
	if (Stm.Success() && Stm.HasRemainingData())
	{
		Stm.Process(this->ExtraLightOverrideMask).Process(this->OriginalExtraLight);
		this->ExtraLightOverrideMask = Stm.Success()
			? this->ExtraLightOverrideMask & AllExtraLightFields : 0;
	}

	this->MapExtraLight.fill(0);
	if (Stm.Success() && Stm.HasRemainingData())
	{
		Stm.Process(this->MapExtraLight);
		if (!Stm.Success())
			this->MapExtraLight.fill(0);
		else
			for (auto& value : this->MapExtraLight)
				value = std::clamp(value, -MaxExtraLight, MaxExtraLight);
	}

	this->LoadPowerBindings(Stm);
}

void ScenarioExt::ExtData::SaveToStream(ScaffoldStreamWriter& Stm)
{
	Extension<ScenarioClass>::SaveToStream(Stm);
	this->Serialize(Stm);

	// RulesClass saves the active values for vehicles, infantry and aircraft.
	Stm.Process(this->ExtraLightOverrideMask).Process(this->OriginalExtraLight).Process(this->MapExtraLight);
	this->SavePowerBindings(Stm);
}

// =============================
// container hooks

DEFINE_HOOK(0x683549, ScenarioClass_CTOR, 0x9)
{
	GET(ScenarioClass*, pItem, EAX);
	ScenarioExt::Allocate(pItem);
	return 0;
}

DEFINE_HOOK(0x6BEB7D, ScenarioClass_DTOR, 0x6)
{
	GET(ScenarioClass*, pItem, ESI);
	ScenarioExt::Remove(pItem);
	return 0;
}

DEFINE_HOOK_AGAIN(0x689470, ScenarioClass_SaveLoad_Prefix, 0x5)
DEFINE_HOOK(0x689310, ScenarioClass_SaveLoad_Prefix, 0x5)
{
	GET_STACK(IStream*, pStm, 0x4);
	ScenarioExt::g_pStm = pStm;
	return 0;
}

DEFINE_HOOK(0x689669, ScenarioClass_Load_Suffix, 0x6)
{
	auto Ext = ScenarioExt::Global();

	ScaffoldByteStream Stm(0);
	if (Stm.ReadBlockFromStream(ScenarioExt::g_pStm))
	{
		ScaffoldStreamReader Reader(Stm);
		if (Reader.Expect(ScenarioExt::Canary) && Reader.RegisterChange(Ext))
			Ext->LoadFromStream(Reader);
	}

	return 0;
}

DEFINE_HOOK(0x68945B, ScenarioClass_Save_Suffix, 0x8)
{
	auto Ext = ScenarioExt::Global();

	ScaffoldByteStream saver(sizeof(*Ext));
	ScaffoldStreamWriter writer(saver);

	writer.Expect(ScenarioExt::Canary);
	writer.RegisterChange(Ext);

	Ext->SaveToStream(writer);
	saver.WriteBlockToStream(ScenarioExt::g_pStm);

	return 0;
}

// Override the displayed mission briefing: 0x65F639 does "mov lParam_8(0xB04CA0), eax",
// which is where the actual briefing text buffer gets stored for rendering.
// If a custom briefing is set, redirect that buffer to our text.
DEFINE_HOOK(0x65F639, MissionBriefing_OverrideBriefing, 0x5)
{
	auto Ext = ScenarioExt::Global();

	if (Ext && Ext->HasCustomBriefing)
		R->EAX(reinterpret_cast<DWORD>(Ext->CustomBriefing));

	return 0;
}
