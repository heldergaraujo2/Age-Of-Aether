// Testes Automation U11 - Itens ORIGINAIS do acervo importados (armas/escudos reais) e uso em equipamento/visual
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaItemTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	UWorld* MakeU11World(const FString& Name)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, *Name);
		if (!World) { return nullptr; }
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.SetCurrentWorld(World);
		World->AddToRoot();
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
		return World;
	}

	void EndU11World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
}

// U11-01: itens originais importados do acervo (Sword02/03, Shield02/03, Axe01): assets reais, equipamento e visual no personagem
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU11OriginalItems, "AgeOfAether.U11.Conteudo_ItensOriginaisImportados",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU11OriginalItems::RunTest(const FString&)
{
	struct FCase { const TCHAR* Id; EAoaEquipmentSlot Slot; const TCHAR* MeshName; int32 Atk; int32 Def; };
	const FCase Cases[] = {
		{ TEXT("aoa.orig.sword02"), EAoaEquipmentSlot::Weapon, TEXT("Equipment/Sword02/Sword02"), 8, 0 },
		{ TEXT("aoa.orig.sword03"), EAoaEquipmentSlot::Weapon, TEXT("Equipment/Sword03/Sword03"), 9, 0 },
		{ TEXT("aoa.orig.axe01"), EAoaEquipmentSlot::Weapon, TEXT("Equipment/Axe01/Axe01"), 11, 0 },
		{ TEXT("aoa.orig.shield02"), EAoaEquipmentSlot::Shield, TEXT("Equipment/Shield02/Shield02"), 0, 4 },
		{ TEXT("aoa.orig.shield03"), EAoaEquipmentSlot::Shield, TEXT("Equipment/Shield03/Shield03"), 0, 5 },
	};
	for (const FCase& C : Cases)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(C.Id);
		TestNotNull(*FString::Printf(TEXT("%s registrado"), C.Id), Def);
		if (!Def) { continue; }
		TestTrue(*FString::Printf(TEXT("%s slot correto"), C.Id), Def->EquipSlot == C.Slot);
		TestEqual(*FString::Printf(TEXT("%s ATQ"), C.Id), Def->AttrMods.Attack, C.Atk);
		TestEqual(*FString::Printf(TEXT("%s DEF"), C.Id), Def->AttrMods.Defense, C.Def);
		TestTrue(*FString::Printf(TEXT("%s aponta para asset original importado"), C.Id), Def->AppearanceAsset.Contains(C.MeshName) && Def->WorldMeshAsset == Def->AppearanceAsset);
		TestNotNull(*FString::Printf(TEXT("%s malha original carrega"), C.Id), LoadObject<UStaticMesh>(nullptr, *Def->WorldMeshAsset));
		TestNotNull(*FString::Printf(TEXT("%s icone carrega"), C.Id), LoadObject<UTexture2D>(nullptr, *Def->IconTexture));
	}
	// item inventado nao existe mais
	TestNull(TEXT("item inventado Cristal do Crepusculo removido"), FAoaItemRegistry::Find(TEXT("aoa.cristal.crepusculo")));

	UWorld* World = MakeU11World(TEXT("AoaU11OrigWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!Char) { EndU11World(World); return false; }
	if (Char->GetCharacterMovement()) { Char->GetCharacterMovement()->SetComponentTickEnabled(false); }
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaEquipmentComponent* Eq = Char->GetEquipment();
	const int32 BaseAtk = Char->GetAttributes()->GetEffectiveAttack();
	const int32 BaseDef = Char->GetAttributes()->GetEffectiveDefense();

	FGuid Sword2Id, AxeId, Shield3Id;
	TestTrue(TEXT("add Sword02"), Inv->TryAdd(TEXT("aoa.orig.sword02"), 1, 0, 0, Sword2Id).bSuccess);
	TestTrue(TEXT("add Axe01"), Inv->TryAdd(TEXT("aoa.orig.axe01"), 1, 2, 0, AxeId).bSuccess);
	TestTrue(TEXT("add Shield03"), Inv->TryAdd(TEXT("aoa.orig.shield03"), 1, 4, 0, Shield3Id).bSuccess);
	TestTrue(TEXT("equipa Sword02"), Eq->TryEquip(Inv, Sword2Id).bSuccess);
	TestEqual(TEXT("ATQ +8 com Sword02"), Char->GetAttributes()->GetEffectiveAttack(), BaseAtk + 8);
	TestNotNull(TEXT("visual da arma criado"), Char->GetWeaponVisual());
	if (Char->GetWeaponVisual() && Char->GetWeaponVisual()->GetStaticMesh())
	{
		TestTrue(TEXT("visual usa malha original Sword02"), Char->GetWeaponVisual()->GetStaticMesh()->GetPathName().Contains(TEXT("Equipment/Sword02/Sword02")));
	}
	TestTrue(TEXT("troca para Axe01"), Eq->TryEquip(Inv, AxeId).bSuccess);
	TestEqual(TEXT("ATQ +11 com Axe01"), Char->GetAttributes()->GetEffectiveAttack(), BaseAtk + 11);
	if (Char->GetWeaponVisual() && Char->GetWeaponVisual()->GetStaticMesh())
	{
		TestTrue(TEXT("visual atualiza para malha original Axe01"), Char->GetWeaponVisual()->GetStaticMesh()->GetPathName().Contains(TEXT("Equipment/Axe01/Axe01")));
	}
	TestTrue(TEXT("equipa Shield03"), Eq->TryEquip(Inv, Shield3Id).bSuccess);
	TestEqual(TEXT("DEF +5 com Shield03"), Char->GetAttributes()->GetEffectiveDefense(), BaseDef + 5);
	TestNotNull(TEXT("visual do escudo criado"), Char->GetShieldVisual());
	if (Char->GetShieldVisual() && Char->GetShieldVisual()->GetStaticMesh())
	{
		TestTrue(TEXT("visual usa malha original Shield03"), Char->GetShieldVisual()->GetStaticMesh()->GetPathName().Contains(TEXT("Equipment/Shield03/Shield03")));
	}
	EndU11World(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
