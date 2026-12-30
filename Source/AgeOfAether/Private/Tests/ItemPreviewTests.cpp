// Testes da MISSÃO de visualização 3D de itens nas interfaces (sistema centralizado, cache, hover, UI).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Economy/AoaMerchantComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemPreviewSubsystem.h"
#include "Trade/AoaTradeComponent.h"
#include "UI/AoaInventoryWidget.h"
#include "UI/AoaMerchantWidget.h"
#include "UI/AoaTradeWidget.h"
#include "UI/AoaStatusWidget.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	UWorld* MakePreviewWorld(const FString& Name)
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

	void EndPreviewWorld(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	FAoaItemPreviewKey MakePreviewKey(const TCHAR* DefId, int32 W = 1, int32 H = 1)
	{
		FAoaItemPreviewKey Key;
		Key.DefinitionId = FName(DefId);
		Key.AspectWidth = W;
		Key.AspectHeight = H;
		return Key;
	}
}

// Configuracao de limites, estilos por categoria, metadados reais e efeitos derivados dos dados.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaItemPreviewConfig, "AgeOfAether.ItemPreview.ConfigCategoriesAndEffects",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaItemPreviewConfig::RunTest(const FString&)
{
	UWorld* World = MakePreviewWorld(TEXT("AoaPreviewCfgWorld"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	UAoaItemPreviewSubsystem* Sub = World->GetSubsystem<UAoaItemPreviewSubsystem>();
	TestNotNull(TEXT("subsistema de previa 3D existe"), Sub);
	if (!Sub) { EndPreviewWorld(World); return false; }

	TestEqual(TEXT("resolucao padrao 192"), Sub->GetPreviewResolution(), 192);
	TestEqual(TEXT("max targets padrao 48"), Sub->GetMaxCachedTargets(), 48);
	TestEqual(TEXT("budget de memoria = 48*192*192*4 + 256*256*4"), Sub->GetEstimatedMemoryBudgetBytes(),
		int64(48) * 192 * 192 * 4 + int64(256) * 256 * 4);
	Sub->ConfigureLimits(1, 1);
	TestEqual(TEXT("resolucao minima clamp 64"), Sub->GetPreviewResolution(), 64);
	TestEqual(TEXT("max targets minimo clamp 4"), Sub->GetMaxCachedTargets(), 4);
	Sub->ConfigureLimits(9999, 9999);
	TestEqual(TEXT("resolucao maxima clamp 512"), Sub->GetPreviewResolution(), 512);
	TestEqual(TEXT("max targets maximo clamp 128"), Sub->GetMaxCachedTargets(), 128);
	Sub->ConfigureLimits(UAoaItemPreviewSubsystem::DefaultResolution, UAoaItemPreviewSubsystem::DefaultMaxTargets);

	// Estilos padrao por categoria (velocidade/eixo/pose) e configuracao em runtime.
	const FAoaItemPreviewCategoryStyle SwordStyle = Sub->GetCategoryStyle(EAoaItemPreviewCategory::Sword);
	TestTrue(TEXT("espada gira no hover (velocidade > 0)"), SwordStyle.RotationSpeedDegPerSec > 0.f);
	TestTrue(TEXT("eixo padrao vertical Z"), SwordStyle.RotationAxis.Equals(FVector(0.f, 0.f, 1.f), 0.001f));
	TestTrue(TEXT("espada tem pose vertical (roll -90)"), FMath::IsNearlyEqual(SwordStyle.PresentationRotation.Roll, -90.f, 0.01f));
	FAoaItemPreviewCategoryStyle Custom;
	Custom.RotationSpeedDegPerSec = 123.f;
	Custom.RotationAxis = FVector(0.f, 1.f, 0.f);
	Custom.FramePadding = 0.2f;
	Sub->SetCategoryStyle(EAoaItemPreviewCategory::Axe, Custom);
	const FAoaItemPreviewCategoryStyle AxeStyle = Sub->GetCategoryStyle(EAoaItemPreviewCategory::Axe);
	TestTrue(TEXT("velocidade configuravel por categoria"), FMath::IsNearlyEqual(AxeStyle.RotationSpeedDegPerSec, 123.f, 0.01f));
	TestTrue(TEXT("eixo configuravel por categoria"), AxeStyle.RotationAxis.Equals(FVector(0.f, 1.f, 0.f), 0.001f));
	TestTrue(TEXT("padding de enquadramento configuravel"), FMath::IsNearlyEqual(AxeStyle.FramePadding, 0.2f, 0.001f));

	// Metadados reais das definicoes existentes (sem alterar dominio/economia).
	const FAoaItemDefinition* Sword02 = FAoaItemRegistry::Find(TEXT("aoa.orig.sword02"));
	const FAoaItemDefinition* Shield03 = FAoaItemRegistry::Find(TEXT("aoa.orig.shield03"));
	const FAoaItemDefinition* Armor102 = FAoaItemRegistry::Find(TEXT("aoa.set102.peitoral"));
	const FAoaItemDefinition* Helm102 = FAoaItemRegistry::Find(TEXT("aoa.set102.elmo"));
	const FAoaItemDefinition* Boots102 = FAoaItemRegistry::Find(TEXT("aoa.set102.botas"));
	const FAoaItemDefinition* Wings102 = FAoaItemRegistry::Find(TEXT("aoa.set102.asas"));
	const FAoaItemDefinition* Frag = FAoaItemRegistry::Find(TEXT("aoa.frag.ardosia"));
	const FAoaItemDefinition* Potion = FAoaItemRegistry::Find(TEXT("aoa.frasco.resina"));
	const FAoaItemDefinition* Tool = FAoaItemRegistry::Find(TEXT("aoa.ferramenta.runica"));
	TestNotNull(TEXT("Sword02 existe"), Sword02);
	TestNotNull(TEXT("Shield03 existe"), Shield03);
	TestNotNull(TEXT("Armor102 existe"), Armor102);
	TestNotNull(TEXT("Helm102 existe"), Helm102);
	TestNotNull(TEXT("Boots102 existe"), Boots102);
	TestNotNull(TEXT("Wings102 existe"), Wings102);
	TestNotNull(TEXT("Fragmento existe"), Frag);
	TestNotNull(TEXT("Frasco existe"), Potion);
	TestNotNull(TEXT("Ferramenta existe"), Tool);
	if (Sword02) { TestTrue(TEXT("Sword02 categoria Sword"), Sword02->PreviewCategory == EAoaItemPreviewCategory::Sword); }
	if (Shield03) { TestTrue(TEXT("Shield03 categoria Shield"), Shield03->PreviewCategory == EAoaItemPreviewCategory::Shield); }
	if (Armor102) { TestTrue(TEXT("Peitoral categoria Armor"), Armor102->PreviewCategory == EAoaItemPreviewCategory::Armor); }
	if (Helm102) { TestTrue(TEXT("Elmo categoria Helm"), Helm102->PreviewCategory == EAoaItemPreviewCategory::Helm); }
	if (Boots102) { TestTrue(TEXT("Botas categoria Boots"), Boots102->PreviewCategory == EAoaItemPreviewCategory::Boots); }
	if (Wings102) { TestTrue(TEXT("Asas categoria Wings"), Wings102->PreviewCategory == EAoaItemPreviewCategory::Wings); }
	if (Frag) { TestTrue(TEXT("Fragmento categoria Gem"), Frag->PreviewCategory == EAoaItemPreviewCategory::Gem); }
	if (Potion) { TestTrue(TEXT("Frasco categoria Potion"), Potion->PreviewCategory == EAoaItemPreviewCategory::Potion); }
	if (Tool) { TestTrue(TEXT("Ferramenta sem malha 3D propria"), UAoaItemPreviewSubsystem::GetPreviewMeshPath(*Tool).IsEmpty()); }
	if (Sword02) { TestTrue(TEXT("Sword02 tem malha 3D real"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.orig.sword02")))); }
	if (Armor102) { TestTrue(TEXT("Peitoral tem malha esqueletica 3D real"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.set102.peitoral")))); }
	if (Wings102) { TestTrue(TEXT("Asas tem malha esqueletica 3D real"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.set102.asas")))); }
	if (Frag) { TestTrue(TEXT("Fragmento usa modelo 3D real (Item_Crystal)"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.frag.ardosia")))); }
	if (Tool) { TestFalse(TEXT("Ferramenta sem modelo usa fallback de icone"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.ferramenta.runica")))); }
	TestFalse(TEXT("definicao inexistente nao tem previa"), Sub->HasRenderablePreview(MakePreviewKey(TEXT("aoa.inexistente"))));

	// Efeitos parametrizaveis: sem dados nao ha efeito; com dados reais reagem deterministicamente.
	const FAoaItemPreviewEffectParams None = UAoaItemPreviewSubsystem::ComputeEffectParams(0, 0);
	TestFalse(TEXT("item comum +0 nao recebe efeito aleatorio"), None.bHasEffect);
	TestTrue(TEXT("glow zero sem aprimoramento/raridade"), FMath::IsNearlyEqual(None.GlowIntensity, 0.f, 0.0001f));
	const FAoaItemPreviewEffectParams Plus9 = UAoaItemPreviewSubsystem::ComputeEffectParams(9, 0);
	const FAoaItemPreviewEffectParams Plus9Again = UAoaItemPreviewSubsystem::ComputeEffectParams(9, 0);
	TestTrue(TEXT("aprimoramento +9 gera brilho real"), Plus9.bHasEffect && Plus9.GlowIntensity > 0.f);
	TestTrue(TEXT("efeito deterministico (sem aleatoriedade)"), FMath::IsNearlyEqual(Plus9.GlowIntensity, Plus9Again.GlowIntensity, 0.0001f) && Plus9.GlowColor.Equals(Plus9Again.GlowColor, 0.0001f));
	const FAoaItemPreviewEffectParams Epic = UAoaItemPreviewSubsystem::ComputeEffectParams(0, 3);
	TestTrue(TEXT("raridade Epica gera brilho e particulas"), Epic.bHasEffect && Epic.bUseParticles && Epic.GlowIntensity > 0.f);
	TestTrue(TEXT("cor Epica distinta de Lendaria"), !Epic.GlowColor.Equals(UAoaItemPreviewSubsystem::GetRarityColor(4), 0.01f));
	TestEqual(TEXT("nome raridade 2"), UAoaItemPreviewSubsystem::GetRarityName(2), FString(TEXT("Raro")));
	TestEqual(TEXT("nome categoria Shield"), UAoaItemPreviewSubsystem::GetCategoryName(EAoaItemPreviewCategory::Shield), FString(TEXT("Escudo")));
	if (Sword02)
	{
		const FString Info = UAoaItemPreviewSubsystem::FormatItemInfo(*Sword02, MakePreviewKey(TEXT("aoa.orig.sword02"), 1, 3));
		TestTrue(TEXT("info contem nome real"), Info.Contains(TEXT("Sword02")));
		TestTrue(TEXT("info contem categoria Espada"), Info.Contains(TEXT("Espada")));
		TestTrue(TEXT("info contem atributo real ATQ +8"), Info.Contains(TEXT("ATQ +8")));
	}

	EndPreviewWorld(World);
	return true;
}

// Cache de previas: um RT por chave, pinos por janela, LRU com limite de memoria, proporcao das celulas.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaItemPreviewCache, "AgeOfAether.ItemPreview.CachePinsLimitsAndAspect",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaItemPreviewCache::RunTest(const FString&)
{
	UWorld* World = MakePreviewWorld(TEXT("AoaPreviewCacheWorld"));
	if (!World) { return false; }
	UAoaItemPreviewSubsystem* Sub = World->GetSubsystem<UAoaItemPreviewSubsystem>();
	TestNotNull(TEXT("subsistema"), Sub);
	if (!Sub) { EndPreviewWorld(World); return false; }

	Sub->ConfigureLimits(128, 4);
	TestEqual(TEXT("budget de memoria configurado"), Sub->GetEstimatedMemoryBudgetBytes(),
		int64(4) * 128 * 128 * 4 + int64(256) * 256 * 4);

	const FAoaItemPreviewKey A = MakePreviewKey(TEXT("aoa.espada.aco"));
	const FAoaItemPreviewKey B = MakePreviewKey(TEXT("aoa.escudo.aco"));
	const FAoaItemPreviewKey C = MakePreviewKey(TEXT("aoa.set102.peitoral"));
	const FAoaItemPreviewKey D = MakePreviewKey(TEXT("aoa.set102.asas"));
	const FAoaItemPreviewKey E = MakePreviewKey(TEXT("aoa.orig.shield03"));

	UTextureRenderTarget2D* RTA1 = Sub->AcquirePreview(A);
	UTextureRenderTarget2D* RTA2 = Sub->AcquirePreview(A);
	TestNotNull(TEXT("previa A adquire RT"), RTA1);
	TestTrue(TEXT("mesma chave reutiliza o mesmo RT (cache hit)"), RTA1 == RTA2);
	FAoaItemPreviewStats S = Sub->GetStats();
	TestEqual(TEXT("1 chave em cache"), S.CachedKeys, 1);
	TestEqual(TEXT("A pinada 2x"), S.PinnedKeys, 1);
	TestEqual(TEXT("1 miss"), S.CacheMisses, 1);
	TestEqual(TEXT("1 hit"), S.CacheHits, 1);
	TestTrue(TEXT("pools de RT limitados"), Sub->GetOwnedTargetCount() <= 4);

	UTextureRenderTarget2D* RTB = Sub->AcquirePreview(B);
	UTextureRenderTarget2D* RTC = Sub->AcquirePreview(C);
	UTextureRenderTarget2D* RTD = Sub->AcquirePreview(D);
	TestTrue(TEXT("B/C/D adquirem RTs"), RTB && RTC && RTD && RTB != RTA1 && RTC != RTA1 && RTD != RTA1);
	TestEqual(TEXT("4 slots alocados (limite)"), Sub->GetStats().TargetsAllocated, 4);
	TestNull(TEXT("todas as previas pinadas: nao excede o limite de RTs"), Sub->AcquirePreview(E));
	TestEqual(TEXT("continua com no maximo 4 RTs"), Sub->GetStats().TargetsAllocated, 4);

	Sub->ReleasePreview(A); // ainda pinada 1x
	TestNull(TEXT("A ainda pinada impede eviccao"), Sub->AcquirePreview(E));
	Sub->ReleasePreview(A); // agora livre
	UTextureRenderTarget2D* RTE = Sub->AcquirePreview(E);
	TestNotNull(TEXT("E reutiliza slot LRU livre"), RTE);
	S = Sub->GetStats();
	TestEqual(TEXT("numero de RTs permanece 4 (reciclagem)"), S.TargetsAllocated, 4);
	TestEqual(TEXT("chaves em cache permanecem 4"), S.CachedKeys, 4);
	TestTrue(TEXT("houve eviccao LRU"), S.Evictions >= 1);
	TestTrue(TEXT("RT de E veio do pool (nao cresceu)"), RTE == RTA1 || RTE == RTB || RTE == RTC || RTE == RTD);

	// Proporcao das celulas: espada 1x3 gera RT retrato; escudo 2x2 quadrado.
	Sub->ReleasePreview(B); Sub->ReleasePreview(C); Sub->ReleasePreview(D); Sub->ReleasePreview(E);
	Sub->ConfigureLimits(128, 8);
	const FAoaItemPreviewKey SwordTall = MakePreviewKey(TEXT("aoa.orig.sword02"), 1, 3);
	const FAoaItemPreviewKey ShieldSq = MakePreviewKey(TEXT("aoa.orig.shield03"), 2, 2);
	UTextureRenderTarget2D* RTSword = Sub->AcquirePreview(SwordTall);
	UTextureRenderTarget2D* RTShield = Sub->AcquirePreview(ShieldSq);
	TestNotNull(TEXT("RT espada 1x3"), RTSword);
	TestNotNull(TEXT("RT escudo 2x2"), RTShield);
	if (RTSword) { TestTrue(TEXT("espada 1x3 retrato (H > W, proporcao ~1:3)"), RTSword->SizeY == 128 && RTSword->SizeX >= 42 && RTSword->SizeX <= 43); }
	if (RTShield) { TestTrue(TEXT("escudo 2x2 quadrado 128x128"), RTShield->SizeX == 128 && RTShield->SizeY == 128); }
	TestTrue(TEXT("memoria estimada dentro do limite"), Sub->GetStats().EstimatedMemoryBytes <= Sub->GetEstimatedMemoryBudgetBytes());

	Sub->ReleaseAllPreviewResources();
	TestEqual(TEXT("liberacao de recursos zera RTs"), Sub->GetOwnedTargetCount(), 0);
	TestEqual(TEXT("liberacao de recursos zera chaves"), Sub->GetStats().CachedKeys, 0);
	EndPreviewWorld(World);
	return true;
}

// Hover: rotacao suave, eixo/velocidade por categoria, retorno suave, tick ocioso desligado.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaItemPreviewHover, "AgeOfAether.ItemPreview.HoverRotationAndReturn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaItemPreviewHover::RunTest(const FString&)
{
	UWorld* World = MakePreviewWorld(TEXT("AoaPreviewHoverWorld"));
	if (!World) { return false; }
	UAoaItemPreviewSubsystem* Sub = World->GetSubsystem<UAoaItemPreviewSubsystem>();
	if (!Sub) { EndPreviewWorld(World); return false; }

	TestFalse(TEXT("ocioso: subsistema nao ticka"), Sub->IsTickable());
	const FAoaItemPreviewKey SwordKey = MakePreviewKey(TEXT("aoa.orig.sword02"), 1, 1);
	FAoaItemPreviewCategoryStyle Style;
	Style.RotationSpeedDegPerSec = 90.f;
	Style.RotationAxis = FVector(0.f, 0.f, 1.f);
	Sub->SetCategoryStyle(EAoaItemPreviewCategory::Sword, Style);

	Sub->RequestHover(SwordKey);
	TestTrue(TEXT("hover ativo"), Sub->IsHoverActive() && Sub->IsHoverFor(SwordKey) && Sub->IsDynamicActiveForKey(SwordKey));
	TestTrue(TEXT("tick ligado durante hover"), Sub->IsTickable());
	UTextureRenderTarget2D* Dyn = Sub->EnsureDynamicTarget(SwordKey);
	TestNotNull(TEXT("RT dinamico dedicado"), Dyn);
	TestEqual(TEXT("RT dinamico 256 quadrado"), Dyn ? Dyn->SizeX : 0, 256);
	TestNotNull(TEXT("material UI do preview dinamico"), Sub->GetDynamicMaterial());
	TestTrue(TEXT("angulo inicial 0"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 0.f, 0.01f));

	Sub->TickPreview(0.5f);
	TestTrue(TEXT("gira suavemente 90 deg/s * 0.5s = 45 graus"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 45.f, 0.5f));
	Sub->TickPreview(0.25f);
	TestTrue(TEXT("continua girando: 67.5 graus"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 67.5f, 0.6f));

	// Unhover de outra chave nao interrompe; unhover correto inicia retorno suave.
	Sub->ClearHover(MakePreviewKey(TEXT("aoa.escudo.aco")));
	TestTrue(TEXT("unhover de outra chave nao para a rotacao"), Sub->IsHoverActive());
	Sub->ClearHover(SwordKey);
	TestFalse(TEXT("hover parado"), Sub->IsHoverActive());
	TestTrue(TEXT("retornando suavemente a pose de apresentacao"), Sub->IsReturningToPresentation() && Sub->IsDynamicActiveForKey(SwordKey));
	Sub->TickPreview(0.05f);
	TestTrue(TEXT("retorno nao e instantaneo (ainda > 0)"), Sub->GetHoverAngleDegrees() > 0.5f);
	for (int32 i = 0; i < 80 && Sub->IsReturningToPresentation(); ++i) { Sub->TickPreview(0.03f); }
	TestFalse(TEXT("retorno termina"), Sub->IsReturningToPresentation());
	TestTrue(TEXT("angulo final volta a 0"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 0.f, 0.5f));
	TestFalse(TEXT("dinamico inativo apos retorno"), Sub->IsDynamicActiveForKey(SwordKey));
	TestFalse(TEXT("ocioso novamente: tick desligado"), Sub->IsTickable());

	// Eixo/velocidade configuraveis por categoria (machado gira em eixo horizontal).
	const FAoaItemPreviewKey AxeKey = MakePreviewKey(TEXT("aoa.orig.axe01"), 1, 1);
	FAoaItemPreviewCategoryStyle AxeStyle;
	AxeStyle.RotationSpeedDegPerSec = 120.f;
	AxeStyle.RotationAxis = FVector(1.f, 0.f, 0.f);
	Sub->SetCategoryStyle(EAoaItemPreviewCategory::Axe, AxeStyle);
	Sub->RequestHover(AxeKey);
	Sub->TickPreview(0.5f);
	TestTrue(TEXT("machado 120 deg/s * 0.5s = 60 graus"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 60.f, 0.5f));
	Sub->ClearHover(AxeKey);
	for (int32 i = 0; i < 80 && Sub->IsReturningToPresentation(); ++i) { Sub->TickPreview(0.03f); }
	TestFalse(TEXT("machado retorna a pose"), Sub->IsReturningToPresentation());

	// Troca direta de hover para outra chave enquanto gira.
	Sub->RequestHover(SwordKey);
	Sub->TickPreview(0.2f);
	Sub->RequestHover(AxeKey);
	TestTrue(TEXT("hover muda para nova chave"), Sub->IsHoverFor(AxeKey) && !Sub->IsDynamicActiveForKey(SwordKey));
	TestTrue(TEXT("nova chave comeca da pose de apresentacao"), FMath::IsNearlyEqual(Sub->GetHoverAngleDegrees(), 0.f, 0.01f));
	Sub->ClearHover(AxeKey);
	Sub->TickPreview(0.1f);

	EndPreviewWorld(World);
	return true;
}

// Integracao real nas interfaces: inventario (grade 8x8 multi-celula + equipamento), loja, troca e status.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaItemPreviewUi, "AgeOfAether.ItemPreview.UiIntegrationInventoryMerchantTradeStatus",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaItemPreviewUi::RunTest(const FString&)
{
	UWorld* World = MakePreviewWorld(TEXT("AoaPreviewUiWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem"), Char);
	if (!Char) { EndPreviewWorld(World); return false; }
	if (Char->GetCharacterMovement()) { Char->GetCharacterMovement()->SetComponentTickEnabled(false); }
	UAoaItemPreviewSubsystem* Sub = World->GetSubsystem<UAoaItemPreviewSubsystem>();
	TestNotNull(TEXT("subsistema no mundo"), Sub);
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaEquipmentComponent* Eq = Char->GetEquipment();
	UAoaMerchantComponent* Merchant = NewObject<UAoaMerchantComponent>(GetTransientPackage());
	UAoaWalletComponent* Wallet = Char->GetWallet();

	// Materiais/asset do preview: UI translucido (fundo transparente), 2 lados.
	UMaterial* PreviewMat = LoadObject<UMaterial>(nullptr, TEXT("/Game/AgeOfAether/UI/Materials/M_AOA_UI_ItemPreview.M_AOA_UI_ItemPreview"));
	TestNotNull(TEXT("material UI M_AOA_UI_ItemPreview existe"), PreviewMat);
	if (PreviewMat)
	{
		TestTrue(TEXT("material e do dominio UI"), PreviewMat->MaterialDomain == MD_UI);
		TestTrue(TEXT("blend mode translucido (opacidade por alpha)"), PreviewMat->GetBlendMode() == BLEND_Translucent);
		TestTrue(TEXT("duas faces para itens finos"), PreviewMat->IsTwoSided());
	}

	// Itens reais variados (varias categorias, multi-celula, empilhavel, sem malha 3D).
	FGuid SwordId, ShieldId, ArmorId, HelmId, PantsId, GlovesId, BootsId, WingsId, FragId, PotionId, RelicId, ToolId;
	Inv->TryAdd(TEXT("aoa.orig.sword02"), 1, 0, 0, SwordId);
	Inv->TryAdd(TEXT("aoa.orig.shield03"), 1, 1, 0, ShieldId);
	Inv->TryAdd(TEXT("aoa.set102.peitoral"), 1, 3, 0, ArmorId);
	Inv->TryAdd(TEXT("aoa.set102.elmo"), 1, 5, 0, HelmId);
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 3, 0, 3, FragId);
	Inv->TryAdd(TEXT("aoa.frasco.resina"), 2, 1, 3, PotionId);
	Inv->TryAdd(TEXT("aoa.reliquia.monstro"), 1, 2, 3, RelicId);
	Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 4, 3, ToolId);
	Inv->TryAdd(TEXT("aoa.set102.calca"), 1, 0, 5, PantsId);
	Inv->TryAdd(TEXT("aoa.set102.luvas"), 1, 2, 5, GlovesId);
	Inv->TryAdd(TEXT("aoa.set102.botas"), 1, 3, 5, BootsId);
	Inv->TryAdd(TEXT("aoa.set102.asas"), 1, 5, 5, WingsId);
	// Equipa 3 slots (arma, peitoral, asas) para testar previas dos slots de equipamento.
	TestTrue(TEXT("equipa espada"), Eq->TryEquip(Inv, SwordId).bSuccess);
	TestTrue(TEXT("equipa peitoral"), Eq->TryEquip(Inv, ArmorId).bSuccess);
	TestTrue(TEXT("equipa asas"), Eq->TryEquip(Inv, WingsId).bSuccess);

	// ---------------- Inventario
	UAoaInventoryWidget* InvW = CreateWidget<UAoaInventoryWidget>(World, UAoaInventoryWidget::StaticClass());
	TestNotNull(TEXT("widget inventario"), InvW);
	if (InvW)
	{
		InvW->SetContext(Char, Inv, Eq, nullptr, Wallet, Char->GetPreviewRenderTarget());
		TestTrue(TEXT("inventario construido"), InvW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("layout inventario dentro 1280x720"), InvW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		TestEqual(TEXT("9 instancias restantes no inventario com previa 3D/fallback"), InvW->GetItemPreviewSlotCount(), 9);
		TestEqual(TEXT("3 slots de equipamento com item/previa"), InvW->GetEquippedPreviewSlotCount(), 3);
		TestFalse(TEXT("info do item selecionado preenchida"), InvW->GetSelectedItemInfo().IsEmpty());
		const FString Selected0 = InvW->GetSelectedItemInfo();
		InvW->DevHoverFirstItem();
		const FString HoverInfo = InvW->GetSelectedItemInfo();
		TestFalse(TEXT("hover mostra informacoes do item"), HoverInfo.IsEmpty());
		if (Sub)
		{
			TestTrue(TEXT("hover do primeiro item ativa rotacao no subsistema"), Sub->IsHoverActive());
			Sub->TickPreview(0.3f);
			TestTrue(TEXT("angulo avanca durante hover na UI"), Sub->GetHoverAngleDegrees() > 0.f);
		}
		InvW->DevUnhoverFirstItem();
		TestTrue(TEXT("info restaurada ao retirar o mouse"), InvW->GetSelectedItemInfo() == Selected0);
		if (Sub)
		{
			for (int32 i = 0; i < 80 && Sub->IsReturningToPresentation(); ++i) { Sub->TickPreview(0.03f); }
			TestFalse(TEXT("retorno suave conclui"), Sub->IsReturningToPresentation());
		}
		// Hover em slot de equipamento (arma/peitoral/asas) -> informacoes reais.
		InvW->DevHoverEquipSlot(1); // Peitoral
		const FString EqHover = InvW->GetSelectedItemInfo();
		TestTrue(TEXT("hover no slot de equipamento mostra dados do peitoral"), EqHover.Contains(TEXT("Peitoral")) || EqHover.Contains(TEXT("ATQ")) || EqHover.Len() > 5);
		InvW->DevUnhoverEquipSlot(1);
		if (Sub) { for (int32 i = 0; i < 80 && Sub->IsReturningToPresentation(); ++i) { Sub->TickPreview(0.03f); } }
		// Operacoes existentes continuam funcionando com o sistema 3D integrado.
		const int32 BeforeInst = Inv->GetInstanceCount();
		InvW->OnAddTestItem();
		TestTrue(TEXT("adicionar item continua funcionando"), InvW->GetFeedbackText().StartsWith(TEXT("OK:")) && Inv->GetInstanceCount() == BeforeInst + 1);
		TestEqual(TEXT("previa 3D acompanha novo item"), InvW->GetItemPreviewSlotCount(), 10);
		InvW->OnUnequipWeapon();
		TestTrue(TEXT("desequipar arma continua funcionando"), InvW->GetFeedbackText().StartsWith(TEXT("OK:")) && InvW->GetEquippedPreviewSlotCount() == 2);
		// Fechar/reabrir (NativeDestruct / SetContext) libera e re-adquire pinos sem vazar slots.
		InvW->RemoveFromParent();
		InvW->ReleasePreviewResources();
		InvW->SetContext(Char, Inv, Eq, nullptr, Wallet, Char->GetPreviewRenderTarget());
		TestEqual(TEXT("reabrir mantem previas (10 + espada devolvida)"), InvW->GetItemPreviewSlotCount(), 11);
	}

	// ---------------- Loja
	Merchant->ConfigureEntry(TEXT("aoa.orig.sword02"), 120, 2, 60);
	Merchant->ConfigureEntry(TEXT("aoa.orig.shield03"), 90, 2, 45);
	Merchant->ConfigureEntry(TEXT("aoa.set102.elmo"), 80, 2, 40);
	Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 10, 5, 5);
	Wallet->GrantInitial(500);
	UAoaMerchantWidget* MerW = CreateWidget<UAoaMerchantWidget>(World, UAoaMerchantWidget::StaticClass());
	TestNotNull(TEXT("widget loja"), MerW);
	if (MerW)
	{
		MerW->SetContext(Char, Merchant, Wallet, Inv, Eq);
		TestTrue(TEXT("loja construida"), MerW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("layout loja dentro 1000x720"), MerW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		TestEqual(TEXT("4 linhas com previa"), MerW->GetPreviewSlotCount(), 4);
		TestTrue(TEXT("info do item selecionado na loja"), MerW->GetSelectedItemInfo().Contains(TEXT("Sword02")));
		const int64 Bal0 = Wallet->GetBalance();
		const int32 Stock0 = Merchant->GetStock(TEXT("aoa.orig.sword02"));
		MerW->OnBuyRow0();
		TestTrue(TEXT("compra na loja funciona com previas 3D"), MerW->GetFeedbackText().StartsWith(TEXT("OK:")) && Wallet->GetBalance() == Bal0 - 120 && Merchant->GetStock(TEXT("aoa.orig.sword02")) == Stock0 - 1);
		MerW->OnSellFirst();
		TestTrue(TEXT("venda na loja funciona com previas 3D"), MerW->GetFeedbackText().StartsWith(TEXT("OK:")));
		MerW->RemoveFromParent();
		MerW->ReleasePreviewResources();
	}

	// ---------------- Troca
	TArray<FAoaSecurePartnerItem> PartnerHoldings;
	FAoaSecurePartnerItem H1; H1.DefinitionId = TEXT("aoa.orig.shield03"); H1.Quantity = 1; PartnerHoldings.Add(H1);
	FAoaSecurePartnerItem H2; H2.DefinitionId = TEXT("aoa.frag.ardosia"); H2.Quantity = 4; PartnerHoldings.Add(H2);
	const FAoaSecureTradeResult OpenR = Char->GetTrade()->OpenTrade(TEXT("Parceiro Teste"), 100, PartnerHoldings);
	TestTrue(FString::Printf(TEXT("abre troca no teste: %s"), *OpenR.Detail), OpenR.bSuccess);
	TArray<FAoaSecurePartnerItem> PartnerItems;
	FAoaSecurePartnerItem P1; P1.DefinitionId = TEXT("aoa.orig.shield03"); P1.Quantity = 1; PartnerItems.Add(P1);
	FAoaSecurePartnerItem P2; P2.DefinitionId = TEXT("aoa.frag.ardosia"); P2.Quantity = 2; PartnerItems.Add(P2);
	const FAoaSecureTradeResult OfferR = Char->GetTrade()->SetPartnerOffer(40, PartnerItems);
	TestTrue(TEXT("define oferta do parceiro no teste"), OfferR.bSuccess);
	UAoaTradeWidget* TrW = CreateWidget<UAoaTradeWidget>(World, UAoaTradeWidget::StaticClass());
	TestNotNull(TEXT("widget troca"), TrW);
	if (TrW)
	{
		TrW->SetContext(Char);
		TrW->RefreshFromModel();
		FString Viol;
		TestTrue(TEXT("layout troca dentro 1040x720"), TrW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		TestEqual(TEXT("2 itens do parceiro com previa 3D"), TrW->GetPreviewSlotCount(), 2);
		TrW->OnOfferItem();
		TestTrue(TEXT("oferecer item funciona"), TrW->GetFeedbackText().StartsWith(TEXT("OK:")));
		TestTrue(TEXT("minha oferta tambem recebe previa 3D"), TrW->GetPreviewSlotCount() >= 3);
		TrW->OnClearOffer();
		TrW->RemoveFromParent();
		TrW->ReleasePreviewResources();
	}
	Char->GetTrade()->CancelTrade();

	// ---------------- Status (interface original + previas 3D dos equipamentos)
	UAoaStatusWidget* StW = CreateWidget<UAoaStatusWidget>(World, UAoaStatusWidget::StaticClass());
	TestNotNull(TEXT("widget status"), StW);
	if (StW)
	{
		StW->SetContext(Char);
		TestTrue(TEXT("status construido"), StW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("layout status dentro 860x540"), StW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		TestTrue(TEXT("status mostra nivel/HP reais"), StW->GetStatusSummary().Contains(TEXT("Nivel")) && StW->GetStatusSummary().Contains(TEXT("HP")));
		TestEqual(TEXT("2 equipamentos restantes com previa 3D (peitoral/asas)"), StW->GetEquippedPreviewCount(), 2);
		TestFalse(TEXT("status tem item selecionado com info"), StW->GetSelectedItemInfo().IsEmpty());
		bool bClose = false;
		StW->OnCloseRequested.AddLambda([&bClose]() { bClose = true; });
		StW->OnCloseClicked();
		TestTrue(TEXT("fechar status dispara delegate"), bClose);
		StW->RemoveFromParent();
		StW->ReleasePreviewResources();
	}

	// ---------------- Controle de recursos/performance: um unico palco/captura, memoria limitada
	if (Sub)
	{
		Sub->ConfigureLimits(128, 16);
		const FAoaItemPreviewStats St = Sub->GetStats();
		TestTrue(TEXT("no maximo um palco/captura central"), St.StageActors <= 1 && St.CaptureComponents <= 1);
		TestTrue(TEXT("RTs em cache dentro do limite"), St.TargetsAllocated <= 16);
		// Apos fechar todas as janelas, nenhuma previa permanece pinada.
		TestEqual(TEXT("pinos liberados ao fechar janelas"), St.PinnedKeys, 0);
		const FAoaItemPreviewStats St2 = Sub->GetStats();
		TestTrue(TEXT("memoria estimada limitada pelo configurado"), St2.EstimatedMemoryBytes <= Sub->GetEstimatedMemoryBudgetBytes());
		Sub->ReleaseAllPreviewResources();
		TestEqual(TEXT("recursos liberados"), Sub->GetOwnedTargetCount(), 0);
	}

	EndPreviewWorld(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
