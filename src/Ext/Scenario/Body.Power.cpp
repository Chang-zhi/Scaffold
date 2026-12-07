#include "Body.h"

#include <HouseClass.h>
#include <TagClass.h>
#include <Utilities/SavegameDef.h>

#include <algorithm>
#include <cstdint>
#include <limits>

namespace
{
	using Scope = ScenarioVariables::Scope;
	using PowerMetric = ScenarioExt::PowerMetric;
	using WriteResult = ScenarioVariables::WriteResult;
	constexpr unsigned int PowerBindingsMarker = 0x31525750; // PWR1

	int SamplePower(const HouseClass& house, PowerMetric metric)
	{
		switch (metric)
		{
		case PowerMetric::Output:
			return house.PowerOutput;
		case PowerMetric::Drain:
			return house.PowerDrain;
		case PowerMetric::Balance:
		default:
			const auto balance = static_cast<std::int64_t>(house.PowerOutput) - house.PowerDrain;
			return static_cast<int>(std::clamp<std::int64_t>(balance,
				std::numeric_limits<int>::min(), std::numeric_limits<int>::max()));
		}
	}

	void NotifyVariableChanged(Scope scope, int index)
	{
		ScenarioClass::Instance->VariablesChanged = true;
		if (scope == Scope::Global)
			TagClass::NotifyGlobalChanged(index);
		else
			TagClass::NotifyLocalChanged(index);
	}
}

bool ScenarioExt::ExtData::BindPowerVariable(Scope scope, int index, HouseClass* house, PowerMetric metric)
{
	if (!ScenarioClass::Instance || !house || index < 0 || metric < PowerMetric::Balance || metric > PowerMetric::Drain)
		return false;

	const auto result = ScenarioVariables::WriteIntegerIfChanged(scope, index, SamplePower(*house, metric));
	if (result == WriteResult::Failed)
		return false;

	const auto existing = std::ranges::find_if(this->PowerBindings, [scope, index](const PowerBinding& binding)
	{
		return binding.Scope == scope && binding.VariableIndex == index;
	});
	if (existing == this->PowerBindings.end())
		this->PowerBindings.push_back({ scope, index, metric, house });
	else
		*existing = { scope, index, metric, house };

	if (result == WriteResult::Changed)
		NotifyVariableChanged(scope, index);
	return true;
}

bool ScenarioExt::ExtData::UnbindPowerVariable(Scope scope, int index)
{
	if (index < 0)
		return false;

	std::erase_if(this->PowerBindings, [scope, index](const PowerBinding& binding)
	{
		return binding.Scope == scope && binding.VariableIndex == index;
	});
	return true;
}

void ScenarioExt::ExtData::RemoveHousePowerBindings(const HouseClass* house)
{
	std::erase_if(this->PowerBindings, [house](const PowerBinding& binding)
	{
		return binding.House == house;
	});
}

void ScenarioExt::ExtData::SyncPowerVariables()
{
	if (!ScenarioClass::Instance)
		return;

	// Swizzling can leave a missing owner null when a saved reference cannot be resolved.
	this->RemoveHousePowerBindings(nullptr);
	for (const auto& [scope, index, metric, house] : this->PowerBindings)
	{
		// Native notifications update trigger bookkeeping. Trigger evaluation starts on the next logic pass.
		if (ScenarioVariables::WriteIntegerIfChanged(scope, index, SamplePower(*house, metric)) == WriteResult::Changed)
			NotifyVariableChanged(scope, index);
	}
}

void ScenarioExt::ExtData::LoadPowerBindings(ScaffoldStreamReader& Stm)
{
	this->PowerBindings.clear();
	if (!Stm.Success() || !Stm.HasRemainingData() || !Stm.Expect(PowerBindingsMarker))
		return;

	unsigned int count = 0;
	if (!Stm.Load(count))
		return;

	std::vector<PowerBinding> bindings;
	for (unsigned int i = 0; i < count; ++i)
	{
		PowerBinding binding {};
		Stm.Process(binding.Scope).Process(binding.VariableIndex).Process(binding.Metric).Process(binding.House, false);
		if (!Stm.Success() || (binding.Scope != Scope::Local && binding.Scope != Scope::Global)
			|| binding.VariableIndex < 0 || binding.Metric < PowerMetric::Balance || binding.Metric > PowerMetric::Drain)
			return;
		bindings.push_back(binding);
	}

	this->PowerBindings.swap(bindings);
	for (auto& binding : this->PowerBindings)
	{
		if (binding.House)
			ScaffoldSwizzle::RegisterPointerForChange(binding.House);
	}
}

void ScenarioExt::ExtData::SavePowerBindings(ScaffoldStreamWriter& Stm) const
{
	if (this->PowerBindings.empty())
		return;

	Stm.Expect(PowerBindingsMarker);
	Stm.Save(static_cast<unsigned int>(this->PowerBindings.size()));
	for (const auto& [scope, index, metric, house] : this->PowerBindings)
	{
		Stm.Save(scope);
		Stm.Save(index);
		Stm.Save(metric);
		Stm.Save(house);
	}
}

// The main loop has just returned from LogicClass::AI, including the HouseClass updates.
DEFINE_HOOK(0x55DCA3, MainLoop_SyncPowerVariables, 0x5)
{
	if (auto* scenario = ScenarioExt::Global())
		scenario->SyncPowerVariables();
	return 0;
}
