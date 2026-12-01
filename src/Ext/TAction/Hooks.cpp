#include "Body.h"

#include <Helpers/Macro.h>

#include <HouseClass.h>
#include <LightSourceClass.h>

#include <Utilities/AresHelper.h>
#include <Utilities/Macro.h>
#include <Ext/Scenario/Body.h>

DEFINE_HOOK(0x6DD8B0, TActionClass_Execute, 0x6)
{
	GET(TActionClass*, pThis, ECX);
	GET_STACK(HouseClass*, pHouse, 0x4);
	GET_STACK(ObjectClass*, pObject, 0x8);
	GET_STACK(TriggerClass*, pTrigger, 0xC);
	GET_STACK(CellStruct const*, pLocation, 0x10);

	bool handled;

	//Debug::Log("[Scaffold Hook]: pThis=%p, pHouse=%p, pObject=%p, pTrigger=%p, pLoc=%p\n",
	//	pThis, pHouse, pObject, pTrigger, pLocation);

	if (pObject)
	{
		Debug::Log("Executing TAction on object: %s\n", pObject->GetTechnoType()->ID);
	}

	R->AL(TActionExt::Execute(pThis, pHouse, pObject, pTrigger, *pLocation, handled));

	return handled ? 0x6DD910 : 0;
}

// Mark the lights after the native action has stored the new RGB component.
// Phobos provides its own deferred refresh when loaded alongside Scaffold.
DEFINE_HOOK_AGAIN(0x6DFDC9, TActionClass_Retint_MarkLightSources, 0xA) // Blue
DEFINE_HOOK_AGAIN(0x6DFD9C, TActionClass_Retint_MarkLightSources, 0xA) // Green
DEFINE_HOOK(0x6DFD6F, TActionClass_Retint_MarkLightSources, 0xA) // Red
{
	if (auto* extension = ScenarioExt::Global(); extension && !AresHelper::CanUsePhobos)
		extension->RefreshRetintedLightSources = true;

	return 0;
}

DEFINE_HOOK(0x6D4464, TacticalClass_Render_RefreshRetintedLightSources, 0x7)
{
	auto* extension = ScenarioExt::Global();
	if (!extension || !extension->RefreshRetintedLightSources)
		return 0;

	extension->RefreshRetintedLightSources = false;
	for (auto* light : LightSourceClass::Array)
	{
		if (light->Activated)
		{
			light->Activated = false;
			light->Activate();
		}
	}

	return 0;
}

DEFINE_HOOK(0x4F1814, PauseMenu_LoadBtn_Enable, 0x8)
{
	auto Ext = ScenarioExt::Global();
	if (Ext && Ext->BlockLoadGame)
		R->ECX(0);

	return 0;
}

DEFINE_HOOK(0x4F1720, PauseMenu_SaveBtn_Enable, 0x5)
{
	auto Ext = ScenarioExt::Global();
	if (Ext && Ext->BlockSaveGame)
	{
		HWND hDlg = reinterpret_cast<HWND>(R->ECX());
		HWND hSaveBtn = GetDlgItem(hDlg, 1311);
		if (hSaveBtn)
			EnableWindow(hSaveBtn, FALSE);
	}

	return 0;
}

//DEFINE_HOOK(0x6DD8D7, TActionClass_Execute_Ares, 0xA)
//{
//	GET(TActionClass* const, pAction, ESI);
//	GET(ObjectClass* const, pObject, ECX);
//
//	GET_STACK(HouseClass* const, pHouse, 0x254);
//	GET_STACK(TriggerClass* const, pTrigger, 0x25C);
//	GET_STACK(CellStruct const*, pLocation, 0x260);
//
//	Debug::Log("[Ares Hook]: pAction=%p, pHouse=%p, pObject=%p, pTrigger=%p, pLoc=%p\n",
//		pAction, pHouse, pObject, pTrigger, pLocation);
//
//	return 0;
//}
