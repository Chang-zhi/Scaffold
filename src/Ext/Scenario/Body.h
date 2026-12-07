#pragma once

#include <ScenarioClass.h>
#include <Interop/Services/ScenarioVariables.h>
#include <Utilities/Container.h>
#include <Utilities/Template.h>

#include <array>
#include <vector>

class ScenarioExt
{
public:
	using base_type = ScenarioClass;

	static constexpr DWORD Canary = 0x51CE7E45;

	enum class ExtraLightTarget : int
	{
		All = 0,
		Vehicle = 1,
		Infantry = 2,
		Aircraft = 3,
		Building = 4,
		Terrain = 5,
		Overlay = 6,
		Ground = 7,
		Animation = 8,
		Smudge = 9,
	};

	enum class PowerMetric : int
	{
		Balance = 0,
		Output = 1,
		Drain = 2,
	};

	class ExtData final : public Extension<ScenarioClass>
	{
	public:
		wchar_t CustomBriefing[0x400];
		bool HasCustomBriefing;

		bool BlockLoadGame;
		bool BlockSaveGame;
		bool RefreshRetintedLightSources = false;

		ExtData(ScenarioClass* OwnerObject) : Extension<ScenarioClass>(OwnerObject)
			, HasCustomBriefing(false)
			, BlockLoadGame(false)
			, BlockSaveGame(false)
		{
			ZeroMemory(CustomBriefing, sizeof(CustomBriefing));
		}

		virtual ~ExtData() = default;

		virtual void InvalidatePointer(void* ptr, bool bRemoved) override { }

		bool SetExtraLight(ExtraLightTarget target, int value);
		bool RestoreExtraLight(ExtraLightTarget target, bool redraw = true);
		int GetMapExtraLight(ExtraLightTarget target) const;

		bool BindPowerVariable(ScenarioVariables::Scope scope, int index, HouseClass* house, PowerMetric metric);
		bool UnbindPowerVariable(ScenarioVariables::Scope scope, int index);
		void RemoveHousePowerBindings(const HouseClass* house);
		void SyncPowerVariables();

		virtual void LoadFromStream(ScaffoldStreamReader& Stm) override;
		virtual void SaveToStream(ScaffoldStreamWriter& Stm) override;

	private:
		std::array<int, 3> OriginalExtraLight {};
		unsigned int ExtraLightOverrideMask = 0;
		std::array<int, 6> MapExtraLight {};

		struct PowerBinding
		{
			ScenarioVariables::Scope Scope;
			int VariableIndex;
			PowerMetric Metric;
			HouseClass* House;
		};
		std::vector<PowerBinding> PowerBindings;

		void LoadPowerBindings(ScaffoldStreamReader& Stm);
		void SavePowerBindings(ScaffoldStreamWriter& Stm) const;

		template <typename T>
		void Serialize(T& Stm);
	};

private:
	static std::unique_ptr<ExtData> Data;

public:
	static IStream* g_pStm;

	static void Allocate(ScenarioClass* pThis);
	static void Remove(ScenarioClass* pThis);
	static void Clear();
	static int GetMapExtraLight(ExtraLightTarget target);
	static int ApplyExtraLightOffset(int brightness, int offset);
	static int AdjustMapBrightness(ExtraLightTarget target, int brightness);
	static void ApplyOverlayExtraLightToShape(REGISTERS* R);

	static ExtData* Global()
	{
		return Data.get();
	}
};
