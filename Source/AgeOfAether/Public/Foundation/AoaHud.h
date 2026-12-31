#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AoaHud.generated.h"

class UAoaHudWidget;
class UAoaAttributeComponent;
class UAoaCombatComponent;
class UAoaEquipmentComponent;
class UAoaWalletComponent;

/**
 * Modelo puro de texto do HUD (testavel sem Slate): HUD apenas APRESENTA o estado real do dominio.
 * Nenhum valor e calculado ou decidido aqui.
 */
struct FAoaHudModel
{
	static FString FormatPosition(const FVector& WorldPosition);
	/** Regiao/fronteira do mundo aberto (26 nucleos originais em 10x10 km) para o rotulo do HUD. */
	static FString FormatRegion(const FVector& WorldPosition);
	/** Rotulo do HUD: "Regiao  (X, Y)" em metros; substitui o antigo texto fixo "Lorencia". */
	static FString FormatLocation(const FVector& WorldPosition);
	static FString FormatVitals(const UAoaAttributeComponent* Attr);
	static FString FormatCombatStats(const UAoaAttributeComponent* Attr, const UAoaEquipmentComponent* Equip, int32 Level);
	static FString FormatWallet(const UAoaWalletComponent* Wallet);
	static FString FormatSkills(const UAoaCombatComponent* Combat, double NowSeconds);
	// U09: nivel/experiencia, alvo selecionado, estado de combate e dano causado/recebido
	static FString FormatProgress(int32 Level, int32 CurrentXP, int32 XPToNext);
	static FString FormatTarget(const FString& TargetName, int32 HP, int32 MaxHP);
	static FString FormatCombatState(bool bInCombat, bool bDead, double RespawnRemaining, int32 LastDealt, int32 LastReceived);
	// U10: linha de evento/agenda e resumo social no HUD
	static FString FormatEvent(const FString& EventName, bool bActive, bool bParticipant, int32 Kills, int32 Objective, double TimeRemaining);
	static FString FormatSocial(int32 PartyMembers, const FString& GuildName, int32 Unread);
};

/**
 * HUD principal (U09.2) no estilo do cliente original MU: barra inferior com slots Q/W/E/R + 1..5,
 * orbes de HP/MP com liquido, SD/AG, XP, botoes originais, localizacao e painel de status opaco.
 * A apresentacao fica em UAoaHudWidget (UMG + PNGs originais OGOCX_HD_HUD/UI); os valores vem do dominio real.
 */
UCLASS()
class AAoaHud : public AHUD
{
	GENERATED_BODY()

public:
	AAoaHud();

	virtual void BeginPlay() override;
	virtual void DrawHUD() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	FORCEINLINE bool IsOverlayVisible() const { return bOverlayVisible; }

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetPositionReadout(const FVector& WorldPosition);

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetToast(const FString& Message, float DurationSeconds = 3.0f, bool bHighlight = false);

	/** Feedback visual da evolucao de nivel (toast dourado + mensagem). */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetLevelUpMessage(int32 NewLevel);

	/** Ultimo resumo textual apresentado (para testes/verificacao). */
	FString GetLastSummary() const { return LastSummary; }
	/** UE-CP-102: resumo do emblema 8x8 da guilda exibido no HUD. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	FString GetEmblemSummary() const;
	/** UE-CP-119: botao "Voar Rapido" do HUD (5 velocidades; resumo/clique para testes). */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	FString GetFlightButtonSummary() const;
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool PressFlightButton();
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool IsPointerOverFlightButton() const;
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool IsAbsolutePositionOverFlightButton(const FVector2D& AbsPosition) const;
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool GetFlightButtonScreenCenter(FVector2D& OutViewportPos) const;
	// UE-CP-121: resumos de jogabilidade do HUD (pocoes, skills 1..5, dano flutuante, area segura)
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetHudGameplaySummary() const;
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetPotionSlotSummary() const;
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetSkillSlotSummary() const;
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetDamageTextSummary() const;
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetZoneText() const;
	FString GetToastMessage() const { return ToastMessage; }
	FORCEINLINE int32 GetHudUpdateCount() const { return HudUpdateCount; }

protected:
	UPROPERTY()
	TObjectPtr<UAoaHudWidget> HudWidget;

	bool bOverlayVisible = false;
	bool bToastHighlighted = false;
	/** Ate quando o toast dourado de evolucao de nivel tem prioridade sobre notificacoes comuns. */
	double LevelUpToastUntil = -1.0;
	FString LastSummary;
	FString ToastMessage;
	double ToastUntilWorldTime = -1.0;
	double UpdateAccumulator = 0.0;
	int32 HudUpdateCount = 0;
};
