#include "Foundation/AoaHud.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "Loot/AoaLootEntity.h"
#include "InputCoreTypes.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "UI/AoaHudWidget.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

FString FAoaHudModel::FormatPosition(const FVector& WorldPosition)
{
	return FString::Printf(TEXT("POS: X=%.0f  Y=%.0f  Z=%.0f"), WorldPosition.X, WorldPosition.Y, WorldPosition.Z);
}

namespace
{
struct FAoaHudRegionNode
{
	const TCHAR* Name;
	float X;
	float Y;
};

// 26 nucleos originais do mundo aberto 10x10 km (centros do planejamento REV02, em cm; 1 km = 100.000 cm).
const FAoaHudRegionNode GAoaHudRegions[] = {
	// X201-Fronteiras: 23 regioes de 25.600 cm em grade 5x5 (Lorencia em 500000,240000).
	{ TEXT("Lorencia"), 500000.f, 240000.f },
	{ TEXT("Dungeon"), 474400.f, 214400.f },
	{ TEXT("Devias"), 500000.f, 214400.f },
	{ TEXT("Noria"), 474400.f, 240000.f },
	{ TEXT("Lost Tower"), 525600.f, 214400.f },
	{ TEXT("World6"), 474400.f, 291200.f },
	{ TEXT("Arena"), 500000.f, 265600.f },
	{ TEXT("Atlans"), 525600.f, 240000.f },
	{ TEXT("Tarkan"), 551200.f, 240000.f },
	{ TEXT("Devil Square"), 474400.f, 265600.f },
	{ TEXT("Icarus"), 551200.f, 214400.f },
	{ TEXT("Blood Castle"), 500000.f, 188800.f },
	{ TEXT("Chaos Castle"), 525600.f, 291200.f },
	{ TEXT("Kalima"), 525600.f, 265600.f },
	{ TEXT("Valley of Loren"), 448800.f, 240000.f },
	{ TEXT("Land of Trials"), 448800.f, 265600.f },
	{ TEXT("Aida"), 448800.f, 214400.f },
	{ TEXT("Crywolf"), 474400.f, 188800.f },
	{ TEXT("Kanturu Ruinas"), 551200.f, 265600.f },
	{ TEXT("Kanturu Reliquias"), 500000.f, 291200.f },
	{ TEXT("Kanturu Camara"), 551200.f, 188800.f },
	{ TEXT("World55"), 448800.f, 188800.f },
	{ TEXT("World56"), 525600.f, 188800.f },
	// Coordenadas legadas do planejamento REV02 (mantidas para compatibilidade de testes/HUD).
	{ TEXT("Lorencia"), 500000.f, 240000.f },
	{ TEXT("Noria"), 350000.f, 190000.f },
	{ TEXT("Elveland"), 660000.f, 230000.f },
	{ TEXT("Loren Market"), 620000.f, 100000.f },
	{ TEXT("Arena"), 380000.f, 100000.f },
	{ TEXT("Devias"), 510000.f, 450000.f },
	{ TEXT("Lost Tower"), 260000.f, 460000.f },
	{ TEXT("Atlans"), 200000.f, 260000.f },
	{ TEXT("Tarkan"), 120000.f, 500000.f },
	{ TEXT("Vulcanus"), 100000.f, 780000.f },
	{ TEXT("Aida"), 710000.f, 500000.f },
	{ TEXT("Icarus"), 590000.f, 600000.f },
	{ TEXT("Kanturu 1 (Ruinas)"), 820000.f, 610000.f },
	{ TEXT("Kanturu 2 (Remain)"), 900000.f, 720000.f },
	{ TEXT("Karutan 1"), 830000.f, 210000.f },
	{ TEXT("Karutan 2"), 930000.f, 120000.f },
	{ TEXT("Crywolf"), 420000.f, 660000.f },
	{ TEXT("Swamp of Calmness"), 630000.f, 740000.f },
	{ TEXT("Raklion 1"), 660000.f, 820000.f },
	{ TEXT("Raklion 2"), 780000.f, 880000.f },
	{ TEXT("Barracks"), 470000.f, 790000.f },
	{ TEXT("Refuge"), 360000.f, 860000.f },
	{ TEXT("Castle Siege"), 760000.f, 930000.f },
	{ TEXT("Land of Trials"), 880000.f, 950000.f },
	{ TEXT("Dungeon"), 505000.f, 350000.f },
};
}

FString FAoaHudModel::FormatRegion(const FVector& WorldPosition)
{
	// Mapas legados (L_Aether_Lorencia / U09) usam coordenadas locais junto a origem: continuam "Lorencia".
	if (FMath::Abs(WorldPosition.X) <= 30000.0 && FMath::Abs(WorldPosition.Y) <= 30000.0)
	{
		return FString(TEXT("Lorencia"));
	}
	// Icarus II (Ventos do Alto): camada aerea acima de Lorencia, centrada em (500000,240000).
	if (WorldPosition.Z > 3500.0 && FMath::Abs(WorldPosition.X - 500000.0) <= 15500.0 && FMath::Abs(WorldPosition.Y - 240000.0) <= 17000.0)
	{
		return FString(TEXT("Icarus II"));
	}
	// Kanturu Core divide a coluna XY com Kanturu Remain (camada DL_Underground em z=-30.000).
	if (WorldPosition.Z < -15000.0)
	{
		if (FMath::Abs(WorldPosition.X - 900000.0) <= 14000.0 && FMath::Abs(WorldPosition.Y - 720000.0) <= 14000.0)
		{
			return FString(TEXT("Kanturu Core"));
		}
		return FString(TEXT("Subsolo"));
	}
	float BestD2 = TNumericLimits<float>::Max();
	const FAoaHudRegionNode* Best = nullptr;
	for (const FAoaHudRegionNode& N : GAoaHudRegions)
	{
		const float Dx = static_cast<float>(WorldPosition.X) - N.X;
		const float Dy = static_cast<float>(WorldPosition.Y) - N.Y;
		const float D2 = Dx * Dx + Dy * Dy;
		if (D2 < BestD2) { BestD2 = D2; Best = &N; }
	}
	if (!Best) { return FString(TEXT("Fronteira")); }
	// Núcleo original = footprint 25.600 x 25.600 cm (metade 12.800 + margem de 400 cm).
	const bool bInsideCore = FMath::Abs(WorldPosition.X - Best->X) <= 13200.0 && FMath::Abs(WorldPosition.Y - Best->Y) <= 13200.0;
	if (bInsideCore)
	{
		return FString(Best->Name);
	}
	return FString::Printf(TEXT("Fronteira - %s"), Best->Name);
}

FString FAoaHudModel::FormatLocation(const FVector& WorldPosition)
{
	return FString::Printf(TEXT("%s  (%d, %d)"), *FormatRegion(WorldPosition),
		static_cast<int32>(FMath::RoundToInt(WorldPosition.X / 100.0)),
		static_cast<int32>(FMath::RoundToInt(WorldPosition.Y / 100.0)));
}

FString FAoaHudModel::FormatVitals(const UAoaAttributeComponent* Attr)
{
	if (!Attr) { return TEXT("HP -/-   MP -/-"); }
	return FString::Printf(TEXT("HP %d/%d   MP %d/%d"), Attr->GetCurrentHP(), Attr->GetMaxHP(), Attr->GetCurrentMana(), Attr->GetMaxMana());
}

FString FAoaHudModel::FormatCombatStats(const UAoaAttributeComponent* Attr, const UAoaEquipmentComponent* Equip, int32 Level)
{
	if (!Attr) { return TEXT("ATQ -  DEF -  NV -"); }
	FString Out = FString::Printf(TEXT("ATQ %d  DEF %d  NV %d"), Attr->GetEffectiveAttack(), Attr->GetEffectiveDefense(), Level);
	if (Equip)
	{
		Out += FString::Printf(TEXT("  |  ARMA: %s  ESCUDO: %s"),
			Equip->HasEquipped(EAoaEquipmentSlot::Weapon) ? TEXT("sim") : TEXT("-"),
			Equip->HasEquipped(EAoaEquipmentSlot::Shield) ? TEXT("sim") : TEXT("-"));
	}
	return Out;
}

FString FAoaHudModel::FormatWallet(const UAoaWalletComponent* Wallet)
{
	if (!Wallet) { return TEXT("Ouro: -"); }
	return FString::Printf(TEXT("Ouro: %lld"), Wallet->GetBalance());
}

FString FAoaHudModel::FormatSkills(const UAoaCombatComponent* Combat, double NowSeconds)
{
	if (!Combat) { return TEXT("ATQ: -  HAB: -"); }
	const double BasicCd = Combat->GetCooldownRemaining(FAoaSkillRegistry::BasicAttackId, NowSeconds);
	const double SkillCd = Combat->GetCooldownRemaining(FAoaSkillRegistry::ArdosianStrikeId, NowSeconds);
	return FString::Printf(TEXT("ATQ[%s]  HAB[%s]"),
		BasicCd <= 0.001 ? TEXT("OK") : *FString::Printf(TEXT("%.1fs"), BasicCd),
		SkillCd <= 0.001 ? TEXT("OK 15MP") : *FString::Printf(TEXT("%.1fs"), SkillCd));
}

FString FAoaHudModel::FormatProgress(int32 Level, int32 CurrentXP, int32 XPToNext)
{
	return FString::Printf(TEXT("NIVEL %d  XP %d/%d"), FMath::Max(1, Level), FMath::Max(0, CurrentXP), FMath::Max(1, XPToNext));
}

FString FAoaHudModel::FormatTarget(const FString& TargetName, int32 HP, int32 MaxHP)
{
	if (TargetName.IsEmpty()) { return TEXT("ALVO: (sem alvo)"); }
	if (MaxHP <= 0) { return FString::Printf(TEXT("ALVO: %s"), *TargetName); }
	return FString::Printf(TEXT("ALVO: %s  HP %d/%d"), *TargetName, FMath::Max(0, HP), MaxHP);
}

FString FAoaHudModel::FormatCombatState(bool bInCombat, bool bDead, double RespawnRemaining, int32 LastDealt, int32 LastReceived)
{
	FString State;
	if (bDead) { State = FString::Printf(TEXT("MORTO (respawn %.1fs)"), FMath::Max(0.0, RespawnRemaining)); }
	else { State = bInCombat ? TEXT("COMBATE") : TEXT("PACIFICO"); }
	return FString::Printf(TEXT("ESTADO: %s  |  DANO CAUSADO -%d  RECEBIDO -%d"), *State, FMath::Max(0, LastDealt), FMath::Max(0, LastReceived));
}

FString FAoaHudModel::FormatEvent(const FString& EventName, bool bActive, bool bParticipant, int32 Kills, int32 Objective, double TimeRemaining)
{
	const int32 Secs = FMath::Max(0, FMath::CeilToInt(TimeRemaining));
	const FString Clock = FString::Printf(TEXT("%02d:%02d"), Secs / 60, Secs % 60);
	if (EventName.IsEmpty()) { return TEXT("EVENTO: nenhum evento (J)"); }
	if (bActive)
	{
		return FString::Printf(TEXT("EVENTO: %s | ATIVO %s | %d/%d%s"), *EventName, *Clock, FMath::Max(0, Kills), FMath::Max(1, Objective), bParticipant ? TEXT(" | INSCRITO") : TEXT(" | J entra"));
	}
	return FString::Printf(TEXT("EVENTO: %s | AGENDADO %s (J)"), *EventName, *Clock);
}

FString FAoaHudModel::FormatSocial(int32 PartyMembers, const FString& GuildName, int32 Unread)
{
	const FString Group = PartyMembers > 0 ? FString::Printf(TEXT("GRUPO %d/5"), PartyMembers) : FString(TEXT("GRUPO nenhum"));
	const FString Guild = GuildName.IsEmpty() ? FString(TEXT("GUILDA nenhuma")) : FString::Printf(TEXT("GUILDA %s"), *GuildName);
	return FString::Printf(TEXT("%s  |  %s  |  CHAT %d (K)"), *Group, *Guild, FMath::Max(0, Unread));
}

AAoaHud::AAoaHud()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AAoaHud::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PC = GetOwningPlayerController();
	if (!PC && GetWorld()) { PC = GetWorld()->GetFirstPlayerController(); }
	if (!PC) { return; }

	HudWidget = CreateWidget<UAoaHudWidget>(PC, UAoaHudWidget::StaticClass());
	if (HudWidget)
	{
		HudWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		HudWidget->AddToViewport(50);
		bOverlayVisible = true;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09.2]: HUD original MU (OGOCX HD) exibido"));
	}
}

void AAoaHud::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
		HudWidget = nullptr;
	}
	bOverlayVisible = false;
	Super::EndPlay(EndPlayReason);
}

FString AAoaHud::GetEmblemSummary() const
{
	return HudWidget ? HudWidget->GetEmblemSummary() : FString(TEXT("hud=null"));
}

FString AAoaHud::GetFlightButtonSummary() const
{
	return HudWidget ? HudWidget->GetFlightButtonSummary() : FString(TEXT("flight_button hud=null"));
}

bool AAoaHud::PressFlightButton()
{
	return HudWidget ? HudWidget->PressFlightButton() : false;
}

bool AAoaHud::IsPointerOverFlightButton() const
{
	return HudWidget ? HudWidget->IsPointerOverFlightButton() : false;
}

bool AAoaHud::IsAbsolutePositionOverFlightButton(const FVector2D& AbsPosition) const
{
	return HudWidget ? HudWidget->IsAbsolutePositionOverFlightButton(AbsPosition) : false;
}

bool AAoaHud::GetFlightButtonScreenCenter(FVector2D& OutViewportPos) const
{
	return HudWidget ? HudWidget->GetFlightButtonScreenCenter(OutViewportPos) : false;
}

FString AAoaHud::GetHudGameplaySummary() const
{
	return HudWidget ? HudWidget->GetHudGameplaySummary() : FString(TEXT("hud=null"));
}

FString AAoaHud::GetPotionSlotSummary() const
{
	return HudWidget ? HudWidget->GetPotionSlotSummary() : FString(TEXT("hud=null"));
}

FString AAoaHud::GetSkillSlotSummary() const
{
	return HudWidget ? HudWidget->GetSkillSlotSummary() : FString(TEXT("hud=null"));
}

FString AAoaHud::GetDamageTextSummary() const
{
	return HudWidget ? HudWidget->GetDamageTextSummary() : FString(TEXT("hud=null"));
}

FString AAoaHud::GetZoneText() const
{
	return HudWidget ? HudWidget->GetZoneText() : FString(TEXT("hud=null"));
}

void AAoaHud::SetPositionReadout(const FVector& WorldPosition)
{
	if (HudWidget) { HudWidget->SetPositionOverride(WorldPosition); }
}

void AAoaHud::SetToast(const FString& Message, float DurationSeconds, bool bHighlight)
{
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	// O toast dourado de evolucao de nivel tem prioridade: notificacoes comuns (morte, loot, etc.) nao o sobrescrevem.
	if (!bHighlight && LevelUpToastUntil >= 0.0 && Now < LevelUpToastUntil)
	{
		return;
	}
	ToastMessage = Message;
	bToastHighlighted = bHighlight;
	if (bHighlight)
	{
		LevelUpToastUntil = Now + FMath::Max(0.2f, DurationSeconds);
	}
	ToastUntilWorldTime = Now + FMath::Max(0.2f, DurationSeconds);
	if (HudWidget) { HudWidget->ShowToast(Message, bHighlight); }
}

void AAoaHud::SetLevelUpMessage(int32 NewLevel)
{
	SetToast(FString::Printf(TEXT("SUBIU DE NIVEL! Nivel %d - atributos aumentados e HP/MP restaurados"), NewLevel), 4.5f, true);
}

void AAoaHud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bOverlayVisible) { return; }
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;

	if (ToastUntilWorldTime >= 0.0 && Now >= ToastUntilWorldTime)
	{
		ToastUntilWorldTime = -1.0;
		LevelUpToastUntil = -1.0;
		bToastHighlighted = false;
		ToastMessage.Empty();
		if (HudWidget) { HudWidget->ClearToast(); }
	}

	UpdateAccumulator += DeltaSeconds;
	if (UpdateAccumulator < 0.1) { return; }
	UpdateAccumulator = 0.0;

	AAoaCharacter* Char = nullptr;
	if (APlayerController* PC = GetOwningPlayerController())
	{
		Char = Cast<AAoaCharacter>(PC->GetPawn());
	}
	if (!Char) { Char = Cast<AAoaCharacter>(GetOwningPawn()); }
	if (!Char) { return; }

	const FVector Pos = Char->GetActorLocation();
	const FString PosLine = FAoaHudModel::FormatPosition(Pos);
	const FString Vitals = FAoaHudModel::FormatVitals(Char->GetAttributes());
	const FString Stats = FAoaHudModel::FormatCombatStats(Char->GetAttributes(), Char->GetEquipment(), Char->CharacterLevel);
	const FString WalletLine = FAoaHudModel::FormatWallet(Char->GetWallet());
	const FString SkillsLine = FAoaHudModel::FormatSkills(Char->GetCombat(), Now);
	const UAoaProgressionComponent* Prog = Char->GetProgression();
	const FString ProgressLine = FAoaHudModel::FormatProgress(Char->GetCharacterLevel(), Prog ? Prog->GetCurrentXP() : 0, Prog ? Prog->GetXPToNext() : 100);
	const FString TargetLine = FAoaHudModel::FormatTarget(Char->GetCurrentTarget() ? Char->GetCurrentTargetName() : FString(), Char->GetCurrentTargetHP(), Char->GetCurrentTargetMaxHP());
	const FString CombatStateLine = FAoaHudModel::FormatCombatState(Char->IsInCombat(), Char->IsPlayerDead(), Char->GetRespawnRemaining(), Char->GetLastDamageDealt(), Char->GetLastDamageReceived());

	if (HudWidget) { HudWidget->RefreshHud(Char, Now); }

	LastSummary = FString::Printf(TEXT("%s | %s | %s | %s | %s | %s | %s | %s"), *Vitals, *Stats, *WalletLine, *ProgressLine, *TargetLine, *CombatStateLine, *PosLine, *SkillsLine);
	++HudUpdateCount;
}

void AAoaHud::DrawHUD()
{
	Super::DrawHUD();
	APlayerController* PC = GetOwningPlayerController();
	if (!Canvas || !PC || !PC->GetPawn() || !GetWorld() || !PC->IsInputKeyDown(EKeys::LeftAlt)) { return; }
	const FVector From = PC->GetPawn()->GetActorLocation();
	TArray<FBox2D> Labels;
	for (TActorIterator<AAoaLootEntity> It(GetWorld()); It && Labels.Num() < 32; ++It)
	{
		const FVector Pos = It->GetActorLocation();
		if (It->bCollected || It->IsHidden() || It->ExpireAtSeconds <= GetWorld()->GetTimeSeconds() ||
			FVector::DistSquared(From, Pos) > 1600.0 * 1600.0) { continue; }
		FVector2D At;
		if (!PC->ProjectWorldLocationToScreen(Pos + FVector(0., 0., 60.), At, true)) { continue; }
		const FString Label = It->GetLootSummary();
		float W = 0.f, H = 0.f;
		GetTextSize(Label, W, H, nullptr, 1.f);
		W += 14.f; H = FMath::Max(20.f, H + 6.f);
		const float X = static_cast<float>(At.X) - W * 0.5f;
		float Y = static_cast<float>(At.Y) - H;
		if (X < 0.f || X + W > Canvas->SizeX || Y > Canvas->SizeY) { continue; }
		for (int32 Row = 0; Row < 6 && Y > 0.f; ++Row, Y -= H + 2.f)
		{
			const FBox2D Rect(FVector2D(X, Y), FVector2D(X + W, Y + H));
			if (Labels.ContainsByPredicate([&Rect](const FBox2D& B) { return B.Intersect(Rect); })) { continue; }
			Labels.Add(Rect);
			DrawRect(FLinearColor(0.006f, 0.008f, 0.012f, 0.86f), X, Y, W, H);
			DrawText(Label, It->Enhancement.HasExcellent() ? FLinearColor(0.35f, 1.f, 0.65f) :
				FLinearColor(1.f, 0.83f, 0.48f), X + 7.f, Y + 3.f);
			break;
		}
	}
}
