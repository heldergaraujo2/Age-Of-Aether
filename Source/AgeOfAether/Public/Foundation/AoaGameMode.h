#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "AoaGameMode.generated.h"

class AAoaCharacter;
class UAoaClientLobbyWidget;
enum class EAoaGameClientEvent : uint8;

/**
 * GameMode do sandbox de fundacao (U03): spawn/posse via PlayerStart,
 * pawn = AAoaCharacter, HUD = AAoaHud. Offline; sem login/rede.
 * No mapa de integracao (L_Aether_IntegrationLab) concede o kit de demonstracao (fixture de sessao).
 */
UCLASS()
class AAoaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAoaGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Lobby/Login/Selecao de Personagem (cliente original): abre no WorldOpen; -AoaSkipLobby pula. */
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void ShowLobby();
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void CloseLobbyAndEnterWorld(const FString& Slot);
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void LogoutToLobby();
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void DevSkipLobby();
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	bool IsLobbyOpen() const;
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	UAoaClientLobbyWidget* GetLobbyWidget() const { return LobbyWidget; }
	FString GetActiveCharacterSlot() const { return ActiveCharacterSlot; }
	/** Astrario CP-122: estado do bootstrap de entrada autorizada pelo Astrario (testes/dev). */
	UFUNCTION(BlueprintCallable, Category = "Lobby") FString GetSelectCharBootstrapSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool IsEntryBootstrapActive() const { return bEntryBootstrap; }
	/** Dev/test: changes an equipment row on the in-process GameServer to validate the map->selection equipment refresh. */
	UFUNCTION(BlueprintCallable, Category = "Lobby") FString DevSetServerEquipment(const FString& CharName, int32 Row, int32 ItemId, int32 Level);
	/** SC-01G dev/test: confirms a class evolution tier (0..3) on the in-process GameServer/DataServer projection. */
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevSetServerClassTier(const FString& CharName, int32 Tier);
	/** SC-01G dev/test: triggers the real return-to-lobby flow from the world (save + Astrarium reload). */
	UFUNCTION(BlueprintCallable, Category = "Lobby") void DevReturnToLobby();
	/** Dev/test: forwards original quest commands (status/tier/prepare/accept/turnin/progress) to the world quest subsystem. */
	UFUNCTION(BlueprintCallable, Category = "Lobby") FString DevQuestCommand(const FString& Command);

protected:
	bool bDemoKitAttempted = false;
	bool bWorldKitAttempted = false;

	// Astrario CP-122: single-use world entry ticket carried from L_SelectChar_Astrarium via GameInstance.
	bool bEntryBootstrap = false;
	int32 EntryPhase = 0; // 0 none, 1 waiting server, 2 login sent, 3 char list sent, 4 select sent, 5 done, 6 failed
	FAoaSelectCharEntryTicket EntryTicket;
	double EntryPhaseStart = 0.0;
	double EntryNextRetry = 0.0;
	int32 EntryAttempts = 0;
	FString EntryFailure;
	FString EntryBootstrapSummary;
	// SC-01: movimento do pawn em jogo sincronizado com o GameServer (F3 13) quando a tile MU muda.
	double NextMoveSyncTime = 0.0;
	int32 LastMoveSyncX = -1;
	int32 LastMoveSyncY = -1;

	void StartPendingWorldEntry();
	void HandleEntryClientEvent(EAoaGameClientEvent Event, int32 Result);
	void FailEntryBootstrap(const FString& Message);

	void TryGrantDemoKit();
	void TryGrantWorldStarter();
	/** P-UE-46 (CP-049): prepara mapa-template de evento (AoA 400, agenda registrada, instancia do URL ?Instance=). */
	void TryPrepareEventMap();
	/** P-UE-46 (CP-050): encontros por instancia (spawners normais + chefe com nivel/recompensa da instancia). */
	void SpawnEventEncounter(AAoaCharacter* Char, const struct FAoaEventInstanceDef& Inst);
	void KickNavigationBounds();
	/** P-UE-35: teleporte de medicao no pacote via -AoaPerfPoint=nome,x,y,z. */
	void ApplyPerfPointTeleport();

	FString PerfPointSpec;
	FTimerHandle PerfPointTimer;
	/** Dev/test: -AoaAutoLogin=account:password preenche o login do lobby (usado na validacao do pacote T27). */
	FString AutoLoginSpec;
	void ApplyAutoLogin();

	UPROPERTY()
	TObjectPtr<UAoaClientLobbyWidget> LobbyWidget = nullptr;
	FString ActiveCharacterSlot;
	bool bLobbyEnabled = false;
	bool bLobbyShownOnce = false;
};
