#include "ScenarioVariables.h"

#include <Interop/ScaffoldInterop.h>
#include <ScenarioClass.h>

namespace
{
	auto GetReader(ScenarioVariables::Scope scope)
	{
		return scope == ScenarioVariables::Scope::Global
			? ScaffoldInterop::Variables_GetGlobal : ScaffoldInterop::Variables_GetLocal;
	}

	auto GetWriter(ScenarioVariables::Scope scope)
	{
		return scope == ScenarioVariables::Scope::Global
			? ScaffoldInterop::Variables_SetGlobal : ScaffoldInterop::Variables_SetLocal;
	}
}

// 本翻译单元是本工程中唯一需要了解“剧本变量如何存储”的地方:
// 上层只依赖 ScenarioVariables 的接口, 不再直接引用 Interop 或 ScenarioClass。

bool ScenarioVariables::TryRead(Scope scope, int index, int& outValue)
{
	return IsValidIndex(scope, index) && TryReadForDisplay(scope, index, outValue);
}

bool ScenarioVariables::TryReadForDisplay(Scope scope, int index, int& outValue)
{
	if (index < 0)
		return false;

	if (const auto get = GetReader(scope))
	{
		int value = 0;
		const auto result = get(index, &value);
		if (FAILED(result))
			return false;

		outValue = result == S_FALSE ? 0 : value;
		return true;
	}

	if (!ScenarioClass::Instance || !IsValidIndex(scope, index))
		return false;

	outValue = scope == Scope::Global
		? static_cast<int>(ScenarioClass::Instance->GlobalVariables[index].Value)
		: static_cast<int>(ScenarioClass::Instance->LocalVariables[index].Value);
	return true;
}

int ScenarioVariables::Read(Scope scope, int index)
{
	int value = 0;
	TryRead(scope, index, value);
	return value;
}

bool ScenarioVariables::TryWrite(Scope scope, int index, int value)
{
	if (!IsValidIndex(scope, index))
		return false;

	bool const bGlobal = (scope == Scope::Global);

	// 提供方会创建缺失的变量, 仅 E_FAIL(ScenarioExt 未初始化)算失败; 无入口则回退原版存储。
	if (const auto set = GetWriter(scope))
		return SUCCEEDED(set(index, value));

	if (!ScenarioClass::Instance)
		return false;

	if (bGlobal)
		ScenarioClass::Instance->GlobalVariables[index].Value = static_cast<char>(value);
	else
		ScenarioClass::Instance->LocalVariables[index].Value = static_cast<char>(value);

	return true;
}

ScenarioVariables::WriteResult ScenarioVariables::WriteIntegerIfChanged(Scope scope, int index, int value)
{
	const auto get = GetReader(scope);
	const auto set = GetWriter(scope);
	if (index < 0 || !get || !set)
		return WriteResult::Failed;

	int previous = 0;
	const auto result = get(index, &previous);
	if (result == S_OK && previous == value)
		return WriteResult::Unchanged;
	if (result != S_OK && result != S_FALSE)
		return WriteResult::Failed;

	return set(index, value) == S_OK ? WriteResult::Changed : WriteResult::Failed;
}
