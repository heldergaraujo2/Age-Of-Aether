// Testes Automation P-UE-46/P-UE-44 (CP-049): portais de evento, validacao de viagem e UI de 38 instancias
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/AoaEventPortalActor.h"
#include "UI/AoaEventInstanceWidget.h"
#include "Events/AoaEventInstanceLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEventPortalRulesTests, "AgeOfAether.World.EventPortalRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEventPortalRulesTests::RunTest(const FString&)
{
	FString Why;
	TestFalse(TEXT("instancia desconhecida recusada"), AAoaEventPortalActor::ValidateTravel(400, TEXT("evt.nao.existe"), Why));
	TestTrue(TEXT("erro preenchido para instancia desconhecida"), !Why.IsEmpty());
	TestFalse(TEXT("Kalima 7 bloqueia Nv.100"), AAoaEventPortalActor::ValidateTravel(100, TEXT("evt.kalima.7"), Why));
	TestTrue(TEXT("Kalima 7 libera Nv.320"), AAoaEventPortalActor::ValidateTravel(320, TEXT("evt.kalima.7"), Why));
	TestFalse(TEXT("BC 1 bloqueia Nv.49"), AAoaEventPortalActor::ValidateTravel(49, TEXT("evt.bc.1"), Why));
	TestTrue(TEXT("BC 1 libera Nv.50"), AAoaEventPortalActor::ValidateTravel(50, TEXT("evt.bc.1"), Why));
	TestTrue(TEXT("familia Kalima aceita evt.kalima.7 Nv.320"), AAoaEventPortalActor::ValidateFamilyAccess(TEXT("Kalima"), TEXT("evt.kalima.7"), 320, Why));
	TestFalse(TEXT("portal BC recusa instancia de Kalima"), AAoaEventPortalActor::ValidateFamilyAccess(TEXT("BC"), TEXT("evt.kalima.7"), 400, Why));
	TestTrue(TEXT("familia DS aceita evt.ds.1_4 Nv.45"), AAoaEventPortalActor::ValidateFamilyAccess(TEXT("DS"), TEXT("evt.ds.1_4"), 45, Why));
	TestEqual(TEXT("options de viagem"), AAoaEventPortalActor::BuildTravelOptions(TEXT("evt.kalima.7")), FString(TEXT("?Instance=evt.kalima.7")));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (TestNotNull(TEXT("mundo transitorio"), World))
	{
		const TCHAR* Families[7] = { TEXT("DS"), TEXT("BC"), TEXT("CC"), TEXT("Kalima"), TEXT("IT"), TEXT("DG"), TEXT("IG") };
		const int32 Expected[7] = { 2, 8, 7, 7, 6, 4, 4 };
		for (int32 i = 0; i < 7; ++i)
		{
			AAoaEventPortalActor* Portal = World->SpawnActor<AAoaEventPortalActor>(AAoaEventPortalActor::StaticClass(), FVector(i * 500.f, 0.f, 0.f), FRotator::ZeroRotator);
			if (TestNotNull(FString::Printf(TEXT("portal %s criado"), Families[i]), Portal))
			{
				Portal->ConfigureFromTemplate(FName(Families[i]));
				TestEqual(FString::Printf(TEXT("template do portal %s"), Families[i]), Portal->GetTemplateId().ToString(), FString(Families[i]));
				TestEqual(FString::Printf(TEXT("instancias da familia %s"), Families[i]), Portal->GetFamilyInstances().Num(), Expected[i]);
				TestTrue(FString::Printf(TEXT("titulo do portal %s"), Families[i]), Portal->GetPortalTitle().Contains(Families[i]) || Portal->GetPortalTitle().Contains(TEXT("Portal")));
				TestTrue(FString::Printf(TEXT("mapa do portal %s existe no catalogo"), Families[i]), UAoaEventInstanceLibrary::TemplateMapPath(UAoaEventInstanceLibrary::FindTemplate(FName(Families[i]))->Family).StartsWith(TEXT("/Game/AgeOfAether/Events/L_AoA_Event_")));
			}
		}
		AAoaEventPortalActor* KalimaPortal = nullptr;
		for (TActorIterator<AAoaEventPortalActor> It(World); It; ++It) { if (It->GetTemplateId() == FName(TEXT("Kalima"))) { KalimaPortal = *It; break; } }
		if (TestNotNull(TEXT("portal Kalima encontrado"), KalimaPortal))
		{
			TestFalse(TEXT("portal Kalima recusa BC sem jogador"), KalimaPortal->CanTravel(nullptr, TEXT("evt.bc.1"), Why));
			TestTrue(TEXT("portal Kalima valida familia pelo metodo estatico"), AAoaEventPortalActor::ValidateFamilyAccess(KalimaPortal->GetTemplateId(), TEXT("evt.kalima.3"), 120, Why));
		}
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEventInstanceUiTests, "AgeOfAether.UI.EventInstancePanel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEventInstanceUiTests::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("mundo transitorio UI"), World)) { return false; }
	UAoaEventInstanceWidget* W = CreateWidget<UAoaEventInstanceWidget>(World, UAoaEventInstanceWidget::StaticClass());
	if (!TestNotNull(TEXT("widget de instancias criado"), W)) { World->DestroyWorld(false); return false; }
	W->SetContext(nullptr, nullptr);
	TestTrue(TEXT("widget construido"), W->IsBuilt());
	TestEqual(TEXT("7 paginas para 38 instancias (6 por pagina)"), W->GetPageCount(), 7);
	TestEqual(TEXT("pagina inicial 0"), W->GetPage(), 0);
	TArray<FName> Ids = W->GetDisplayedInstanceIds();
	TestEqual(TEXT("6 linhas na pagina 0"), Ids.Num(), 6);
	if (Ids.Num() == 6)
	{
		TestEqual(TEXT("primeira instancia evt.ds.1_4"), Ids[0].ToString(), FString(TEXT("evt.ds.1_4")));
		TestEqual(TEXT("ultima da pagina 0 evt.bc.4"), Ids[5].ToString(), FString(TEXT("evt.bc.4")));
	}
	FString Viol;
	TestTrue(TEXT("layout do painel dentro de 1040x720"), W->VerifyLayoutWithinBounds(Viol));
	W->NextPage(); TestEqual(TEXT("NextPage -> 1"), W->GetPage(), 1);
	W->PrevPage(); TestEqual(TEXT("PrevPage -> 0"), W->GetPage(), 0);
	W->PrevPage(); TestEqual(TEXT("PrevPage wrap -> 6"), W->GetPage(), 6);
	Ids = W->GetDisplayedInstanceIds();
	TestEqual(TEXT("ultima pagina tem 2 instancias"), Ids.Num(), 2);
	if (Ids.Num() == 2)
	{
		TestEqual(TEXT("penultima instancia evt.ig.3"), Ids[0].ToString(), FString(TEXT("evt.ig.3")));
		TestEqual(TEXT("ultima instancia evt.ig.4"), Ids[1].ToString(), FString(TEXT("evt.ig.4")));
	}
	W->NextPage(); TestEqual(TEXT("NextPage wrap -> 0"), W->GetPage(), 0);

	// Filtro por portal: portal Kalima abre na pagina que contem a primeira instancia Kalima (indice 17 -> pagina 2)
	AAoaEventPortalActor* Portal = World->SpawnActor<AAoaEventPortalActor>(AAoaEventPortalActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (Portal)
	{
		Portal->ConfigureFromTemplate(TEXT("Kalima"));
		W->SetContext(nullptr, Portal);
		TestEqual(TEXT("portal Kalima abre pagina 2"), W->GetPage(), 2);
		Ids = W->GetDisplayedInstanceIds();
		TestTrue(TEXT("pagina 2 do portal Kalima contem evt.kalima.1"), Ids.Contains(FName(TEXT("evt.kalima.1"))));
	}
	W->EnterInstance(TEXT("evt.nao.existe"));
	TestTrue(TEXT("entrada invalida gera feedback de falha"), W->GetFeedbackText().StartsWith(TEXT("Falha")));
	World->DestroyWorld(false);
	return true;
}

#endif
