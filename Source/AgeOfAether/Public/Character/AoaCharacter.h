#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/AoaCombatComponent.h"
#include "Items/AoaItemTypes.h"
#include "Persistence/AoaSaveSubsystem.h"
#include "AoaCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class USkeletalMeshComponent;
class UPoseableMeshComponent;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UAnimSequence;
class UAoaDragonBlendAnimInstance;
class UAoaInventoryComponent;
class UAoaEquipmentComponent;
class UAoaAttributeComponent;
class UAoaWalletComponent;
class UAoaInventoryWidget;
class UAoaMerchantWidget;
class UAoaEventWidget;
class UAoaEventInstanceWidget;
class AAoaEventPortalActor;
class UAoaSocialWidget;
class UAoaTradeWidget;
class UAoaStatusWidget;
class UAoaClientCharacterWidget;
class UAoaClientFriendsWidget;
class UAoaClientMenuWidget;
class UAoaClientNpcDialogWidget;
class UAoaClassicInventoryWidget;
class UAoaClassicMerchantWidget;
class UAoaClassicTradeWidget;
class UAoaClientPartyWidget;
class UAoaClientGuildWidget;
class UAoaClientSkillsWidget;
class UAoaClientQuestWidget;
class UAoaClassicShopWidget;
class UAoaClassicChaosMixWidget;
class UAoaClassicJewelsWidget;
class UAoaClassicWarpWidget;
class UAoaClassicQuestChainWidget;
class UAoaClassicCashShopWidget;
class UAoaClassicGensWidget;
class UAoaClassicNpcTalkWidget;
class UAoaClassicExpandedInventoryWidget;
class UAoaClassicWarehouseWidget;
class UAoaClassicMasterTreeWidget;
class UAoaClassicMinimapWidget;
class UAoaClassicConfigEditorWidget;
class UAoaSocialComponent;
class UAoaTradeComponent;
class UUserWidget;
class AAoaMerchantActor;
class AAoaEnemyActor;
class UAoaProgressionComponent;
class UAoaAttributeComponent;
class UPointLightComponent;

UENUM(BlueprintType)
enum class EAoaAnimState : uint8
{
	Idle,
	Move,
	Attack,
	Skill,
	Hit,
	Death
};

/** UE-CP-121: numero de dano flutuante (HUD projeta no mundo e anima subindo/explodindo como no cliente original). */
USTRUCT(BlueprintType)
struct FAoaFloatingText
{
	GENERATED_BODY()

	UPROPERTY() FVector WorldLoc = FVector::ZeroVector;
	UPROPERTY() FString Text;
	UPROPERTY() FLinearColor Color = FLinearColor::White;
	UPROPERTY() double StartTime = 0.0;
	UPROPERTY() double Duration = 0.82;
	UPROPERTY() bool bCritical = false;
	UPROPERTY() float Seed = 0.0f;
};

/** Modos da camera (U09.1):
 *  Follow = acompanhamento padrao (spring arm + control rotation);
 *  FreeMove = camera livre 3D para posicionamento (F10 1o toque: WASD/mouse/Space/C);
 *  FollowCustom = posicionamento confirmado (F10 2o toque): camera acompanha o personagem mantendo
 *                 exatamente o deslocamento relativo e a rotacao escolhidos (sem girar com o personagem). */
UENUM(BlueprintType)
enum class EAoaCameraMode : uint8
{
	Follow,
	FreeMove,
	FollowCustom
};

/**
 * Personagem do sandbox/fundacao (U03 -> R03-F/U05/U07):
 * - Capsule + CharacterMovement + spring arm (contratos U03 preservados);
 * - Malha esqueletica REAL do personagem original PlayerHero (R03-X): armadura 102 original
 *   do acervo (Data/Player v10) montada sobre o esqueleto Bip01 canonico + clipes autorais
 *   procedurais (player.bmd 0x0C permanece bloqueado); animacao single-node Act00..05;
 * - Componentes de dominio: inventario 8x8, equipamento, atributos, combate, carteira;
 * - Aparencia de equipamento (Sword01/Shield01 reais) derivada do estado efetivo;
 * - Preview frontal 3D via SceneCapture/RenderTarget baseado no estado real (sem ator duplicado no mundo).
 * Entrada: mapeamentos legados (WASD/mouse/I/1-5) + acoes de demo (L/6/7/8/9/0/E/clique).
 */
UCLASS()
class AAoaCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AAoaCharacter();

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	FORCEINLINE USpringArmComponent* GetSpringArm() const { return SpringArm; }
	FORCEINLINE UCameraComponent* GetCamera() const { return Camera; }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	UAoaInventoryComponent* GetInventory() const;

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	UAoaEquipmentComponent* GetEquipment() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	UAoaAttributeComponent* GetAttributes() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	UAoaCombatComponent* GetCombat() const;

	UFUNCTION(BlueprintCallable, Category = "Economy")
	UAoaWalletComponent* GetWallet() const;

	UFUNCTION(BlueprintCallable, Category = "Social")
	UAoaSocialComponent* GetSocial() const;

	UFUNCTION(BlueprintCallable, Category = "Trade")
	UAoaTradeComponent* GetTrade() const;

	UFUNCTION(BlueprintCallable, Category = "Visual")
	USkeletalMeshComponent* GetCharacterMesh() const { return CharacterMesh; }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	UAoaInventoryWidget* GetInventoryWidget() const;

	UFUNCTION(BlueprintCallable, Category = "Economy")
	UAoaMerchantWidget* GetMerchantWidget() const;

	UFUNCTION(BlueprintCallable, Category = "Visual")
	UTextureRenderTarget2D* GetPreviewRenderTarget() const { return PreviewRenderTarget; }

	UFUNCTION(BlueprintCallable, Category = "Visual")
	bool IsPreviewCaptureValid() const;

	UFUNCTION(BlueprintCallable, Category = "Visual")
	UStaticMeshComponent* GetWeaponVisual() const { return SwordVisual; }

	UFUNCTION(BlueprintCallable, Category = "Visual")
	UStaticMeshComponent* GetShieldVisual() const { return ShieldVisual; }

	UFUNCTION(BlueprintCallable, Category = "Visual")
	USkeletalMeshComponent* GetWingVisual() const { return WingVisual; }

	/** Nome do clipe single-node atualmente em reproducao (prova de animacao real ligada a eventos). */
	UFUNCTION(BlueprintCallable, Category = "Visual")
	FString GetCurrentClipName() const { return CurrentClipName; }

	/** Quantidade de clipes originais de player.bmd carregados (18: 11 espada+escudo + 7 duas maos). */
	UFUNCTION(BlueprintCallable, Category = "Visual")
	int32 GetLoadedClipCount() const;

	/** Modo caminhada (MaxWalkSpeed = WalkSpeed*0.5 -> clipe Walk Act01) vs corrida (Run Act06). */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool IsWalkMode() const { return bWalkMode; }

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void DevSetWalkMode(bool bWalk);

	/** Peca visual de equipamento/base visivel no momento (validacao de aparencia real). */
	UFUNCTION(BlueprintCallable, Category = "Visual")
	bool IsEquipmentPieceVisible(EAoaEquipmentSlot Slot) const;
	// UE-CP-119: Asas de Dragao (SK_Asas_Dragon + 8 animacoes), voo para cima e botao Voar Rapido (5 velocidades)
	UFUNCTION(BlueprintCallable, Category = "Visual")
	USkeletalMeshComponent* GetDragonWingsVisual() const { return DragonWingsVisual; }
	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool IsFlightEnabled() const { return bFlightEnabled; }
	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool IsFlying() const { return bFlying; }
	UFUNCTION(BlueprintCallable, Category = "Movement")
	int32 GetFlightSpeedLevel() const { return FlightSpeedLevel; }
	UFUNCTION(BlueprintCallable, Category = "Movement")
	float GetFlightSpeedForLevel(int32 Level) const;
	UFUNCTION(BlueprintCallable, Category = "Movement")
	float GetFlightSpeed() const { return GetFlightSpeedForLevel(FlightSpeedLevel); }
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void CycleFlightSpeedLevel();
	UFUNCTION(BlueprintCallable, Category = "Movement")
	FString GetFlightSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Movement")
	FString DevFlightCommand(const FString& Command);
	// UE-CP-119: Arcana VFX (271 efeitos do pacote ArcanaFX mapeados por classe/nome de magia em arcana_vfx.json)
	UFUNCTION(BlueprintCallable, Category = "VFX")
	FString GetArcanaVfxSummary() const;
	UFUNCTION(BlueprintCallable, Category = "VFX")
	FString DevArcanaCommand(const FString& Command);
	UFUNCTION(BlueprintCallable, Category = "VFX")
	int32 GetArcanaSpawnCount() const { return ArcanaSpawnCount; }
	UFUNCTION(BlueprintCallable, Category = "VFX")
	FString GetArcanaLastKey() const { return ArcanaLastKey; }

	/** UE-CP-104: resumo da armadura modular Dragon (5 pecas + animacoes proprias) para testes/dev. */
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	FString GetDragonArmorSummary() const;
	/** UE-CP-104: aciona clipes do jogador (idle/walk/run/attack/skill/reset) para validar as animacoes Dragon. */
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	FString DevDragonCommand(const FString& Command);

	UFUNCTION(BlueprintCallable, Category = "Visual")
	void DevPlayDeath();

	UFUNCTION(BlueprintCallable, Category = "Visual")
	void DevResetAnim();

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void DevUnequipSlot(EAoaEquipmentSlot Slot);

	// ---------------------------------------------------------------- Camera livre (F10, U09.1)
	/** F10: Follow -> FreeMove (1o toque: posicionamento 3D livre); FreeMove -> FollowCustom (2o toque:
	 *  confirma e a camera acompanha o personagem mantendo deslocamento relativo e rotacao escolhidos);
	 *  FollowCustom -> FreeMove (proximo toque: libera novamente para ajustes). */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void ToggleFreeCamera();

	/** F9: restaura o posicionamento padrao da camera de acompanhamento (spring arm + control rotation). */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void ReturnToFollowCamera();

	UFUNCTION(BlueprintCallable, Category = "Camera")
	EAoaCameraMode GetCameraMode() const { return CameraMode; }

	UFUNCTION(BlueprintCallable, Category = "Camera")
	FVector GetFreeCameraLocation() const { return FreeCamLocation; }

	UFUNCTION(BlueprintCallable, Category = "Camera")
	FRotator GetFreeCameraRotation() const { return FreeCamRotation; }

	/** Deslocamento relativo (espaco do mundo) e rotacao preservados ao confirmar o 2o F10. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	FVector GetCustomCameraOffset() const { return CustomCamOffset; }

	UFUNCTION(BlueprintCallable, Category = "Camera")
	FRotator GetCustomCameraRotation() const { return CustomCamRotation; }

	/** Move a camera livre por um delta (usado em testes/demo PIE; o input real usa WASD + mouse). */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void DevMoveFreeCamera(FVector Delta, FRotator DeltaRot);

	// ---------------------------------------------------------------- Movimentacao por clique (U09.1)
	/** Move o personagem ate o destino via NavMesh (sem teletransporte); atualiza/interrompe caminho atual. */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool RequestMoveToLocation(const FVector& WorldLocation, bool bProjectToNavMesh = true);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void CancelClickMove(bool bStopMovement = true);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool IsClickMoving() const { return bClickMoving; }

	UFUNCTION(BlueprintCallable, Category = "Movement")
	FVector GetClickDestination() const { return ClickDestination; }

	UFUNCTION(BlueprintCallable, Category = "Movement")
	FVector GetClickCurrentPoint() const { return ClickPathPoints.IsValidIndex(ClickPathIndex) ? ClickPathPoints[ClickPathIndex] : ClickDestination; }

	UFUNCTION(BlueprintCallable, Category = "Movement")
	bool IsFreeCameraActive() const { return CameraMode == EAoaCameraMode::FreeMove; }

	/** Simula o clique esquerdo na posicao de tela informada (testes/PIE); retorna o tipo classificado. */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	FString DevClickAtScreenPosition(float ScreenX, float ScreenY);

	/** Hook de teste: injeta um caminho direto (sem NavMesh) para validar o seguidor de caminho real. */
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void DevSetClickPath(const TArray<FVector>& Points);

	/** Processa o clique esquerdo real do jogador (action ClickMoveOrInteract). */
	void OnClickMoveOrInteract();

	/** Restaura cursor/input mode de gameplay (clique esquerdo) apos fechar UI. */
	void ApplyGameplayInputMode();

	UFUNCTION(BlueprintCallable, Category = "Identity")
	FGuid GetPlayerId() const { return PlayerId; }

	// ---- UE-CP-094: PvP real (morte de personagem reporta guerra de guilda ao GameServer)
	/** Nome usado em PvP (Social PlayerName; fallback nome do ator). */
	UFUNCTION(BlueprintCallable, Category = "Identity")
	FString GetPvpName() const;

	UFUNCTION(BlueprintCallable, Category = "Identity")
	bool SetPvpName(const FString& InName);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetPvpKillCount() const { return PvpKillCount; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString GetLastPvpKillResult() const { return LastPvpKillResult; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString GetPvpSummary() const;

	/** Reporta kill PvP ao GameServer (AwardGuildWarKill) a partir do evento real de morte do combate. */
	void ReportPvpKill(AAoaCharacter* Victim);
	/** UE-CP-109: o ataque PvP pode causar dano? Consulta GameServer (area segura/NonPK/nivel minimo/duelo). */
	bool CanDealPvpDamageTo(const AAoaCharacter* Victim, FString* OutReason = nullptr) const;

	// ---------------------------------------------------------------- Progressao / morte / estado de combate (U09)
	UFUNCTION(BlueprintCallable, Category = "Progression")
	UAoaProgressionComponent* GetProgression() const { return Progression; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetCharacterLevel() const { return CharacterLevel; }

	/** Reaplica os bonus da Arvore Master e os atributos primarios base (config runtime.json -> master_tree). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void RefreshMasterAttributes();
	/** UE-CP-122: sincroniza as linhas de equipamento 0..11 com o GameServer (desativa durante o stream F3 31). */
	void SetSuppressEquipmentSync(bool bIn) { bSuppressEquipmentSync = bIn; }
	UFUNCTION(BlueprintCallable, Category = "Equipment") void SyncEquipmentToServer();

	/** Atributos primarios efetivos (base + bonus da Arvore Master): usados em requisitos de item/habilidade. */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaPrimaryAttrs GetEffectivePrimaryStats() const;
	int32 GetLevelPointBudget() const;
	int32 GetAvailableLevelPoints() const;
	bool SpendLevelPoint(int32 Stat);
	bool RestoreAssignedPoints(const FAoaPrimaryAttrs& Points);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FString GetPrimaryStatsText() const;

	/** Concede XP ao personagem; niveis ganhos aplicam crescimento de atributos e feedback visual. */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void GrantXP(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool IsPlayerDead() const { return bPlayerDead; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetDeathCount() const { return DeathCount; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	double GetRespawnRemaining() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetRespawnPoint(FVector Point);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void RespawnPlayer();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	AAoaEnemyActor* GetCurrentTarget() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString GetCurrentTargetName() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetCurrentTargetHP() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetCurrentTargetMaxHP() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool IsInCombat() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetLastDamageDealt() const { return LastDamageDealt; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetLastDamageReceived() const { return LastDamageReceived; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetTotalDamageDealt() const { return TotalDamageDealt; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetTotalDamageReceived() const { return TotalDamageReceived; }

	/** Kit inicial do mapa-mundo (U09): 400 ouro + 1 frasco (arma e comprada no comerciante). */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void GrantWorldStarterKit();

	// ---------------------------------------------------------------- UI / foco
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleInventory();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseInventory();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleMerchant();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseMerchant();

	// U10: paineis de Agenda/Eventos (J), Social/Chat (K) e Troca (T)
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleEventPanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseEventPanel();

	/** P-UE-46 (CP-049): selecao das 38 instancias de evento (tecla N ou clique em portal no Mundo Aberto). */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleEventInstancePanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void OpenEventInstancePanel(AAoaEventPortalActor* InPortal);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseEventInstancePanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	UAoaEventInstanceWidget* GetEventInstanceWidget() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleSocialPanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseSocialPanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleTradePanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseTradePanel();

	/** Janela de Status do personagem (V): atributos reais + equipamento com previas 3D. */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void ToggleStatusPanel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseStatusPanel();

	/** Cliente original: janela Personagem/Status (C), My Friend (F), Menu do Sistema (U)/Opcoes (Esc) e dialogo de NPC. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleCharacterPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseCharacterPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientFriendsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientFriendsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientMenuPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void OpenClientOptionsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientMenuPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void OpenNpcDialog(AAoaMerchantActor* MerchantActor);
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseNpcDialog();
	/** Abre a loja do NPC diretamente (usado pelo dialogo de NPC e pela tecla L). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void OpenMerchantWindow(AAoaMerchantActor* MerchantActor);
	/** Fecha todas as janelas/overlays (usado ao voltar para o lobby). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseAllOverlays();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientCharacterWidget* GetClientCharacterWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientFriendsWidget* GetClientFriendsWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientMenuWidget* GetClientMenuWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientNpcDialogWidget* GetNpcDialogWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicInventoryWidget* GetClassicInventoryWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicMerchantWidget* GetClassicMerchantWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicTradeWidget* GetClassicTradeWidget() const;

	/** Cliente original lote 2: Party (P), Guild (G), Skills (S), Quest/Missoes (Y) e MU Item Shop (X). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientPartyPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientPartyPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientPartyWidget* GetClientPartyWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientGuildPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientGuildPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientGuildWidget* GetClientGuildWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientSkillsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientSkillsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientSkillsWidget* GetClientSkillsWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientQuestPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientQuestPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClientQuestWidget* GetClientQuestWidget() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClassicShopPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClassicShopPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicShopWidget* GetClassicShopWidget() const;
	/** Chaos Machine / Item Mix original (tecla M). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientChaosMixPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientChaosMixPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicChaosMixWidget* GetClassicChaosMixWidget() const;
	/** UE-CP-107: Jewels / Opcoes do item (Exc/Set e joias via UI, tecla F4). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientJewelsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientJewelsPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicJewelsWidget* GetClassicJewelsWidget() const;
	/** Warp / Viagem original (tecla B). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientWarpPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientWarpPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicWarpWidget* GetClassicWarpWidget() const;
	/** Ordens de Marlon / Quests originais (tecla O). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientQuestChainPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientQuestChainPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicQuestChainWidget* GetClassicQuestChainWidget() const;
	/** MU Cash Shop original (tecla X): produtos/pacotes de cashshop.json com compra real em Cash Points. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientCashShopPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientCashShopPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicCashShopWidget* GetClassicCashShopWidget() const;
	/** Gens System original (tecla F3): Vanert/Duprian, rank, simbolo, contribuicao e recompensa com entrega de itens. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientGensPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientGensPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicGensWidget* GetClassicGensWidget() const;
	/** NpcTalk original (UE-CP-099): dialogo de Leo (371), Papai Noel (465) e mordomos Gens (543/544) via GameClient. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void OpenNpcTalkPanel(int32 NpcClass);
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseNpcTalkPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicNpcTalkWidget* GetClassicNpcTalkWidget() const;
	/** Inventario Expandido original (tecla K): grade 8 x linhas (8 base + 4 por expansao, ate 16) com item mu.7330. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientExpandedInventoryPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientExpandedInventoryPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicExpandedInventoryWidget* GetClassicExpandedInventoryWidget() const;
	/** Armazem classico (tecla Z) com persistencia no DataServer dedicado (C1 05:00 / C2 05:30). */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientWarehousePanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientWarehousePanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicWarehouseWidget* GetClassicWarehouseWidget() const;
	/** Arvore Master original (tecla R): 275 nos do MasterSkillTree.txt com aprendizado e persistencia. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientMasterTreePanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientMasterTreePanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicMasterTreeWidget* GetClassicMasterTreeWidget() const;
	/** Minimapa / radar no HUD (tecla Tab): jogador, inimigos, NPCs, portais, regiao e tile MU. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientMinimapPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ShowClientMinimap();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void HideClientMinimap();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	bool IsClientMinimapVisible() const;
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicMinimapWidget* GetClassicMinimapWidget() const;
	/** Abre o minimapa automaticamente ao entrar no mundo (se habilitado no runtime). */
	void AutoOpenClientMinimap();
	/** Editor de Configuracoes em jogo (tecla F7): edita e aplica runtime.json. */
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void ToggleClientConfigEditorPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	void CloseClientConfigEditorPanel();
	UFUNCTION(BlueprintCallable, Category = "UI|Client")
	UAoaClassicConfigEditorWidget* GetClassicConfigEditorWidget() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	UAoaStatusWidget* GetStatusWidget() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	UAoaEventWidget* GetEventWidget() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	UAoaSocialWidget* GetSocialWidget() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	UAoaTradeWidget* GetTradeWidget() const;

	/** Hook de verificacao PIE/MCP da U10 (status/acoes de dominio; sem regras novas). */
	UFUNCTION(BlueprintCallable, Category = "U10")
	FString DevU10Command(const FString& Command);

	/** Hook de verificacao PIE/MCP do sistema central de previas 3D de itens (stats/perf/demo). */
	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString DevItemPreviewCommand(const FString& Command);

	/** Hook de verificacao PIE/MCP da camada de dados original (items, monsters, spawns, skills, configs). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	FString DevGameDataCommand(const FString& Command);

	/** Hook de verificacao PIE/MCP do ConnectServer reconstruido (status/start/stop/restart/reload/list). */
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer")
	FString DevConnectServerCommand(const FString& Command);

	/** Hook de verificacao PIE/MCP do GameServer reconstruido (status/start/stop/restart/reload/sessions/accounts/live). */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer")
	FString DevGameServerCommand(const FString& Command);

	/** Hook de verificacao PIE/MCP do JoinServer reconstruido (status/start/stop/restart/reload/accounts/sessions/servers/counters/live). */
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer")
	FString DevJoinServerCommand(const FString& Command);

	/** Hook de verificacao PIE/MCP do DataServer reconstruido (status/start/stop/restart/reload/accounts/chars <acc>/counters/save). */
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer")
	FString DevDataServerCommand(const FString& Command);

	/** Classe do personagem (DefaultClassInfo do MuServer: 0 DW, 1 DK, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF). */
	UFUNCTION(BlueprintCallable, Category = "Character")
	int32 GetCharacterClassIndex() const { return CharacterClassIndex; }
	UFUNCTION(BlueprintCallable, Category = "Character")
	void SetCharacterClassIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Character")
	FString GetCharacterClassCode() const;
	UFUNCTION(BlueprintCallable, Category = "Character")
	bool SetCharacterClassCode(const FString& Code);
	static FString ClassCodeFromIndex(int32 Index);
	static int32 ClassIndexFromCode(const FString& Code);

	/** SC-01G: raw server-confirmed evolution state (DataServer Quest[7]); never inferred from level/items. */
	void SetConfirmedClassTier(int32 InRawTier);
	/** Applies class + confirmed tier together before the final visual assembly (world entry bootstrap). */
	void ApplyConfirmedClassIdentity(int32 InClassIndex, int32 InRawTier);
	int32 GetConfirmedClassTier() const { return ConfirmedClassTier; }
	/** Resolved active modular set ID (e.g. BK_02), empty when legacy/invalid. */
	FString GetResolvedModularSetId() const;
	/** Read-only diagnostic summary (set, pieces, idle, pose mode) for PIE/logs/tests. */
	UFUNCTION(BlueprintCallable, Category = "Character|Modular") FString GetModularVisualSummary() const;
	/** SC-01G dev/test: forces visual animation states (idle/move/attack) without changing gameplay. */
	UFUNCTION(BlueprintCallable, Category = "Character|Modular") FString DevModularPreview(const FString& Mode);
	/** SC-01G dev/test: previews the open-helmet runtime variant (face/head kept, hair strands suppressed). */
	UFUNCTION(BlueprintCallable, Category = "Character|Modular") FString DevSetOpenHelmPreview(bool bEnabled);

	/** Habilidade selecionada para o botao direito/Skills (id do registro, ex.: "mu.4" Fire Ball). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	FName GetSelectedSkillId() const { return SelectedSkillId; }
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetSelectedSkill(FName SkillId) { SelectedSkillId = SkillId; }
	/** Hook de verificacao PIE/MCP das habilidades originais (reload/count/info/select/cast). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString DevSkillCommand(const FString& Command);

	// ---------------------------------------------------------------- UE-CP-121: jogabilidade original (safe zone, asas flutuando, pocoes, hotbar, dano flutuante, animacoes)
	UFUNCTION(BlueprintCallable, Category = "Gameplay") bool IsInSafeZone() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") bool IsWingHoverMode() const { return bWingHoverMode; }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") bool HasWingsEquipped() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString GetSafeZoneSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString GetPlayabilitySummary() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString DevPlayabilityCommand(const FString& Command);
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString TryUsePotionSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "Gameplay") bool SelectSkillSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "Gameplay") bool AssignSkillSlot(int32 SlotIndex, FName SkillId);
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FName GetSkillSlot(int32 SlotIndex) const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") int32 GetActiveSkillSlot() const { return ActiveSkillSlot; }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString GetQuickSlotSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString GetFloatingTextSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") FString GetAnimationSummary();
	int32 GetPotionSlotCountAndIcon(int32 SlotIndex, FString& OutIconName) const;
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void DevSpawnFloatingText(const FString& Text, float Duration = 3.0f, float OffsetZ = 170.f, bool bRed = false);
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void UseQuickPotionHP() { TryUsePotionSlot(0); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void UseQuickPotionMP() { TryUsePotionSlot(1); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void UseQuickPotionSD() { TryUsePotionSlot(2); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void UseQuickPotionOther() { TryUsePotionSlot(3); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void SelectSkillSlot1() { SelectSkillSlot(0); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void SelectSkillSlot2() { SelectSkillSlot(1); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void SelectSkillSlot3() { SelectSkillSlot(2); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void SelectSkillSlot4() { SelectSkillSlot(3); }
	UFUNCTION(BlueprintCallable, Category = "Gameplay") void SelectSkillSlot5() { SelectSkillSlot(4); }
	const TArray<FAoaFloatingText>& GetFloatingTexts() const { return FloatingTexts; }
	FString GetCurrentClipNameForHud() const { return CurrentClipName; }
	int32 GetFloatingTextSpawnedCount() const { return FloatingTextSpawnedCount; }
	FString GetWingHoverClipName() const { return bUsingWingFlyClip ? TEXT("fly") : TEXT("ground"); }

	/** U13: limite superior efetivo de pitch da camera no modo Follow (sempre negativo: nunca abaixo do personagem). */
	float GetCameraPitchUpperLimit() const { return -25.f; }
	UFUNCTION(BlueprintCallable, Category = "U13")
	FString DevU13Command(const FString& Command);

	// ---------------------------------------------------------------- Persistencia local (U12 1o ciclo)
	UFUNCTION(BlueprintCallable, Category = "Persistence")
	FAoaSaveResult QuickSaveGame();

	UFUNCTION(BlueprintCallable, Category = "Persistence")
	FAoaSaveResult QuickLoadGame();

	UFUNCTION(BlueprintCallable, Category = "Persistence")
	FString DevU12Command(const FString& Command);

	/** Aplica estado carregado de save (atributos derivados, aparencia, ranking, idle). */
	void OnStateLoaded();
	void RestoreCharacterLevel(int32 NewLevel);

	// ---------------------------------------------------------------- Acoes de dominio (teclas de demo)
	void DevAdd();
	void DevRemove();
	void DevSplit();
	void DevMerge();
	void DevMove();
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void DevEquipFirst();
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void DevUnequipWeapon();
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void DevUnequipShield();
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void DevEquipDefinition(FName DefinitionId);

	/** Helper de teste/dev: tenta equipar a primeira instancia da definicao e retorna o resultado textual. */
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	FString DevTryEquipDefinition(const FString& DefinitionId);

	/** UE-CP-120: usa um item do inventario; Tomo de Magias ensina todas as magias da classe. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FString UseInventoryItem(const FGuid& InstanceId);

	/** Mensagem amigavel do ultimo uso de item (inventario/HUD). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FString GetLastItemUseMessage() const { return LastItemUseMessage; }

	/** Helper de teste/dev: usa a primeira instancia da definicao e retorna o resultado textual. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FString DevUseItem(const FString& DefinitionId);
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void DevBuyDefinition(FName DefinitionId);
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void DevSellDefinition(FName DefinitionId);
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void DevBuyFirst();
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void DevSellFirst();
	UFUNCTION(BlueprintCallable, Category = "Loot")
	void DevDiscardFirst();
	UFUNCTION(BlueprintCallable, Category = "Loot")
	void TryCollectNearestLoot();
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void TryBasicAttackNearest();
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void TryUseSkillNearest();

	/** Kit de demonstracao do laboratorio (fixture de sessao, concedido pelo GameMode no mapa de integracao). */
	void GrantDemoKit();

	/** Toast/notificacao no HUD (apresentacao). */
	void Notify(const FString& Message, float DurationSeconds = 3.5f);

	// ---------------------------------------------------------------- Test hooks (R03-F)
	void DebugLookUp(float Value);
	void DebugMoveForward(float Value);
	void DebugMoveRight(float Value);
	/** Relogio controlado para testes automation (valores < 0 usam o tempo real do mundo). */
	void SetDebugClockOverride(double Seconds) { DebugClockOverride = Seconds; }
	FORCEINLINE int32 GetLookUpCallCount() const { return LookUpCallCount; }
	FORCEINLINE int32 GetLookUpLogCount() const { return LookUpLogCount; }
	UFUNCTION(BlueprintCallable, Category = "Visual")
	EAoaAnimState GetAnimState() const { return AnimState; }
	bool IsInputModeGameAndUI() const;
	bool IsMouseCursorShown() const;

	// Parametros editaveis (camera) — sem copiar constantes de terceiros
	UPROPERTY(EditAnywhere, Category = "Camera")
	float CameraDistance = 1700.f; // U09.2: distancia original MU (Xulek DEFAULT_CAMERA_DISTANCE=1700)
	/** Rotacao padrao da camera de acompanhamento (Xulek: pitch 135.87 => -44.13; yaw -41.99 => camera a SE olhando NW). */
	FRotator DefaultFollowRotation = FRotator(-44.13f, 132.0f, 0.f);

	UPROPERTY(EditAnywhere, Category = "Camera")
	float CameraPitchMin = -40.f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float CameraPitchMax = 80.f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float CameraFOV = 60.f; // U09.2: FOV vertical original 35 graus (Xulek) => ~60 horizontal em 16:9

	/** Velocidade da camera livre (F10) em cm/s. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float FreeCamSpeed = 700.f;

	/** Sensibilidade do mouse na camera livre (F10). */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float FreeCamLookSensitivity = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Movement")
	float WalkSpeed = 400.f;

	UPROPERTY(EditAnywhere, Category = "Progression")
	int32 CharacterLevel = 1;

	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 BaseMaxHP = 100;

	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 BaseMaxMana = 60;

	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 BaseAttack = 10;

	UPROPERTY(EditAnywhere, Category = "Combat")
	int32 BaseDefense = 5;

	/** Tempo (s) para renascer apos a morte no ponto seguro; HP/MP cheios, sem perda de XP/inventario. */
	UPROPERTY(EditAnywhere, Category = "Combat")
	float PlayerRespawnSeconds = 3.0f;

	// ---------------------------------------------------------------- Mundo Aberto: gates de nivel/quest (P-UE-44)
	/** Chaves de quest/evento/posse que liberam portoes com requisito alem do nivel (ex.: quest.refuge_gate). */
	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	TArray<FName> UnlockedWorldGates;

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	void UnlockWorldGate(FName GateKey);

	/** Ultima mensagem de bloqueio de portao do mundo aberto (para testes/HUD). */
	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FString LastGateBlockMessage;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Camera")
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	UCameraComponent* Camera;

	/** Malha REAL Monster06 (substitui o cubo placeholder do U03). */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	USkeletalMeshComponent* CharacterMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	USceneCaptureComponent2D* PreviewCapture;

	UPROPERTY()
	UTextureRenderTarget2D* PreviewRenderTarget = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Inventory")
	UAoaInventoryComponent* Inventory;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	UAoaEquipmentComponent* Equipment;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	UAoaAttributeComponent* Attributes;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	UAoaCombatComponent* Combat;

	UPROPERTY(VisibleAnywhere, Category = "Economy")
	UAoaWalletComponent* Wallet;

	UPROPERTY(VisibleAnywhere, Category = "Progression")
	UAoaProgressionComponent* Progression;

	UPROPERTY(VisibleAnywhere, Category = "Social")
	UAoaSocialComponent* Social;

	/** Classe do personagem (DefaultClassInfo 0..6); padrao DK (1). Aplicada pelo lobby/GameServer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character")
	int32 CharacterClassIndex = 1;

	UPROPERTY(VisibleAnywhere, Category = "Trade")
	UAoaTradeComponent* Trade;

	/** Skill escolhida na janela Skills (botao direito / Habilidade); None usa o Golpe Ardosiano padrao. */
	FName SelectedSkillId;

	/** UE-CP-120: mensagem amigavel do ultimo uso de item (ex.: Tomo de Magias). */
	FString LastItemUseMessage;

	// ---- UE-CP-121: estado de jogabilidade (safe zone / asas flutuando / pocoes / hotbar / dano flutuante)
	FName SkillSlots[5];
	int32 ActiveSkillSlot = -1;
	TArray<FAoaFloatingText> FloatingTexts;
	int32 FloatingTextSpawnedCount = 0;
	FString LastFloatingText;
	FString LastSkillAnimName;
	double NextPotionUseTime = 0.0;
	float CurrentWingHoverZ = 0.f;
	bool bPrevWingHoverForAnim = false;

	UPROPERTY()
	UPointLightComponent* LevelUpLight = nullptr;

	UPROPERTY()
	TObjectPtr<AAoaEnemyActor> CurrentTarget = nullptr;

	/** Aparencia de equipamento derivada do estado (criada ao equipar, destruida ao desequipar). */
	UPROPERTY()
	UStaticMeshComponent* SwordVisual = nullptr;

	UPROPERTY()
	UStaticMeshComponent* ShieldVisual = nullptr;

	/** Asa real Wing02 (SkeletalMesh proprio + anim) ligada ao osso Bone05 (Xulek DefaultWingBoneLink=47). */
	UPROPERTY()
	USkeletalMeshComponent* WingVisual = nullptr;
	UPROPERTY() UStaticMeshComponent* StaticWingVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* ClassTorsoVisual = nullptr;
	FName MountedWingId;
	bool bTownPose = false;
	void UpdateWeaponPose(bool bTown);

	/** Pecas base (set 01) e de equipamento (set 102) como SkeletalMeshes separados com leader pose. */
	UPROPERTY() USkeletalMeshComponent* BaseHelmVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* BaseGloveVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* BasePantVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* BaseBootVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* EquipHelmVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* EquipArmorVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* EquipGloveVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* EquipPantVisual = nullptr;
	UPROPERTY() USkeletalMeshComponent* EquipBootVisual = nullptr;

	// SC-01G: corpo modular (5 regioes no rig da familia + Idle modular). O ator legado CharacterMesh
	// permanece oculto como driver de armas/asas/set 102/Dragon e pose retarget para estados nao-Idle.
	UPROPERTY() TArray<TObjectPtr<UPoseableMeshComponent>> ModularVisuals; // 0 Helm,1 Armor,2 Gloves,3 Pants,4 Boots
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ModularPoseDriver = nullptr;
	UPROPERTY() TObjectPtr<UAnimSequence> ModularIdleAsset = nullptr;
	FString ModularSetId;
	FString ModularIdleName;
	int32 ModularClassIndex = -1;
	bool bModularActive = false;
	bool bModularIdlePlaying = false;
	bool bOpenHelmActive = false;
	bool bForceOpenHelmForTest = false;
	bool bPreviewForceMove = false;
	int32 ConfirmedClassTier = 0;
	void DestroyModularVisuals();
	void RefreshModularBodyVisuals();
	void UpdateModularBodyPose();
	bool IsGroundIdleForModularIdle() const;
	bool IsModularArmedIdle() const;
	bool IsOpenHelmEquipped() const;
	void AttachModularAccessories();
	void RestoreLegacyAccessories();
	void SuppressModularHair();

	// UE-CP-106: armadura modular Dragon (Elmo/Peitoral/Luvas/Calca/Botas) - meshes proprias no esqueleto
	// SK_Dragon_Skeleton. SOMENTE o Idle AN_Vigilia vem do pacote Dragon; TODAS as demais animacoes (walk, run,
	// attack1-4, skill1-2, hit, death e two-hand) sao as ORIGINAIS do jogo retargetadas para o esqueleto Dragon
	// (Characters/DragonArmor/Retarget/AN_Dragon_*Original). Transicoes suaves via UAoaDragonBlendAnimInstance.
	// Indices: 0 Helm, 1 Armor (pose driver/leader + blend anim instance), 2 Gloves, 3 Pants, 4 Boots.
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> DragonArmorVisuals;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> DragonMasterVisual = nullptr;
	UPROPERTY() TObjectPtr<class UAoaDragonBlendAnimInstance> DragonAnimInstance = nullptr;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonIdleAnim = nullptr;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> DragonOriginalAnims; // indexado pelo numero Act (1..17)
	UPROPERTY() TObjectPtr<UAnimSequence> DragonCurrentAnim = nullptr;
	FString DragonCurrentClipName;
	float DragonBlendTime = 0.18f;
	bool bDragonAnyEquipped = false;
	bool bDragonPiecesEquipped[5] = { false, false, false, false, false };
	void LoadDragonBlendTime();
	void SyncDragonAnimation(UAnimSequence* Clip, bool bLoop);
	void ApplyDragonDefaultAnimation();
	// UE-CP-119: Asas de Dragao (visual proprio + animacoes) e voo (MOVE_Flying com Space/Shift e botao Voar Rapido)
	// UE-CP-121: jogabilidade original (config runtime.json -> wing_hover / potions, safe_zones.json, animacoes raw do player.bmd)
	bool bGameplayCfgLoaded = false;
	bool bWingHoverEnabled = true;
	bool bWingHoverSafeZoneGrounded = true;
	int32 WingFlyActIndex = 34;      // PlayerAction.PlayerFly (player.bmd action 34)
	int32 WingStopFlyActIndex = 11;  // PlayerAction.PlayerStopFly (player.bmd action 11)
	float SafeZoneSpeed = 300.f;
	float NormalRunSpeed = 400.f;
	float WingFlySpeed = 440.f;
	float WingHoverZOffset = 0.f;
	float WingHoverLerp = 8.f;
	bool bWingHoverMode = false;
	bool bUsingWingFlyClip = false;
	mutable bool bSafeZoneLoaded = false;
	mutable TSet<uint32> SafeZoneTileSet;
	double PotionCooldownSeconds = 0.4;
	int32 PotionPct[24] = { 10, 20, 30, 40, 20, 30, 40, 25, 35, 45, 10, 5, 25, 10, 45, 20, 100, 100, 65, 0, 0, 0, 0, 0 };
	UPROPERTY() TMap<int32, TObjectPtr<UAnimSequence>> RawActClips;
	void LoadGameplayConfig();
	void EnsureSafeZonesLoaded() const;
	bool IsMuTileSafeZone(int32 Map, int32 X, int32 Y) const;
	void UpdateSafeZoneAndLocomotionSpeed(float DeltaSeconds);
	UAnimSequence* GetRawActClip(int32 ActIndex);
	UAnimSequence* GetLocomotionClipFor(bool bIdle);
	UAnimSequence* PickSkillAnim(const FAoaSkillDef* Def);
	void SpawnFloatingText(const FVector& WorldLoc, const FString& Text, const FLinearColor& Color, double Duration, bool bCritical = false);
	FString UsePotionInternal(int32 SlotIndex, bool bFromSlot);
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> DragonWingsVisual = nullptr;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> DragonWingsAnims;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonWingsCurrentAnim = nullptr;
	FString DragonWingsCurrentClip;
	bool DragonWingsCurrentLoop = true;
	double DragonWingsClipStart = 0.0;
	float DragonWingsClipRate = 1.0f;
	bool bDragonWingsEquipped = false;
	bool bDragonWingsWasEquipped = false;
	int32 DragonWingsLoopState = 6;
	FVector DragonWingsOffset = FVector(0.f, 0.f, 137.f);
	float DragonWingsPitch = 0.f;
	float DragonWingsYaw = 0.f;
	float DragonWingsRoll = 0.f;
	float DragonWingsScale = 1.9f;
	float DragonWingsAnimRate = 1.0f;
	void EnsureDragonWingsLoaded();
	void PlayDragonWingsClip(int32 Index, bool bLoop);
	void SyncDragonWingsAnim(bool bForce = false);
	bool bFlightCfgEnabled = true;
	bool bFlightEnabled = false;
	bool bFlying = false;
	bool bFlyUpHeld = false;
	bool bFlyDownHeld = false;
	int32 FlightSpeedLevel = 1;
	TArray<float> FlightSpeedLevels;
	float FlightMaxAltitude = 8000.f;
	float FlightBaseGroundZ = 0.f;
	bool bFlightConfigLoaded = false;
	void LoadFlightConfig();
	void UpdateFlight(float DeltaSeconds);
	void SetFlying(bool bNewFlying);
	void HandleFlyUpPressed(); void HandleFlyUpReleased();
	void HandleFlyDownPressed(); void HandleFlyDownReleased();
	// UE-CP-119: Arcana VFX
	TMap<FString, FString> ArcanaByClass[7];
	bool bArcanaMapLoaded = false;
	float ArcanaSizeMultiplier = 1.0f;
	float ArcanaBrightness = 1.0f;
	float ArcanaPlaybackSpeed = 1.0f;
	int32 ArcanaQuality = 2;
	int32 ArcanaSpawnCount = 0;
	FString ArcanaLastKey;
	FString ArcanaLastSkill;
	int32 ArcanaLastClass = -1;
	void EnsureArcanaMapLoaded();
	FName FindArcanaKeyForSkill(int32 ClassIndex, const FString& DisplayName) const;
	bool SpawnArcanaEffectForSkill(const FAoaSkillDef& Skill, AActor* Target);
	bool SpawnArcanaEffectByKey(const FString& Key, const FVector& CasterGround, const FRotator& Rot, const FVector& Destination, bool bUseDestination);

	UPROPERTY()
	UAoaInventoryWidget* InventoryWidget = nullptr;

	UPROPERTY()
	UAoaMerchantWidget* MerchantWidget = nullptr;

	UPROPERTY()
	UAoaEventWidget* EventWidget = nullptr;

	UPROPERTY()
	UAoaEventInstanceWidget* EventInstanceWidget = nullptr;

	UPROPERTY()
	UAoaSocialWidget* SocialWidget = nullptr;

	UPROPERTY()
	UAoaTradeWidget* TradeWidget = nullptr;

	UPROPERTY()
	UAoaStatusWidget* StatusWidget = nullptr;

	UPROPERTY()
	UAoaClientCharacterWidget* ClientCharacterWidget = nullptr;
	UPROPERTY()
	UAoaClientFriendsWidget* ClientFriendsWidget = nullptr;
	UPROPERTY()
	UAoaClientMenuWidget* ClientMenuWidget = nullptr;
	UPROPERTY()
	UAoaClientNpcDialogWidget* NpcDialogWidget = nullptr;
	UPROPERTY()
	UAoaClassicInventoryWidget* ClassicInventoryWidget = nullptr;
	UPROPERTY()
	UAoaClassicMerchantWidget* ClassicMerchantWidget = nullptr;
	UPROPERTY()
	UAoaClassicTradeWidget* ClassicTradeWidget = nullptr;
	UPROPERTY()
	UAoaClientPartyWidget* ClientPartyWidget = nullptr;
	UPROPERTY()
	UAoaClientGuildWidget* ClientGuildWidget = nullptr;
	UPROPERTY()
	UAoaClientSkillsWidget* ClientSkillsWidget = nullptr;
	UPROPERTY()
	UAoaClientQuestWidget* ClientQuestWidget = nullptr;
	UPROPERTY()
	UAoaClassicShopWidget* ClassicShopWidget = nullptr;
	UPROPERTY()
	UAoaClassicChaosMixWidget* ClassicChaosMixWidget = nullptr;
	UPROPERTY()
	UAoaClassicJewelsWidget* ClassicJewelsWidget = nullptr;
	UPROPERTY()
	UAoaClassicWarpWidget* ClassicWarpWidget = nullptr;
	UPROPERTY()
	UAoaClassicQuestChainWidget* ClassicQuestChainWidget = nullptr;
	UPROPERTY()
	UAoaClassicCashShopWidget* ClassicCashShopWidget = nullptr;
	UPROPERTY()
	UAoaClassicGensWidget* ClassicGensWidget = nullptr;
	UPROPERTY()
	UAoaClassicNpcTalkWidget* ClassicNpcTalkWidget = nullptr;
	UPROPERTY()
	UAoaClassicExpandedInventoryWidget* ClassicExpandedInventoryWidget = nullptr;
	UPROPERTY()
	UAoaClassicWarehouseWidget* ClassicWarehouseWidget = nullptr;
	UPROPERTY()
	UAoaClassicMasterTreeWidget* ClassicMasterTreeWidget = nullptr;
	UPROPERTY()
	UAoaClassicMinimapWidget* ClassicMinimapWidget = nullptr;
	UPROPERTY()
	UAoaClassicConfigEditorWidget* ClassicConfigEditorWidget = nullptr;

	UPROPERTY()
	AAoaMerchantActor* OpenMerchant = nullptr;

	UPROPERTY()
	UAnimSequence* AnimIdle = nullptr;

	UPROPERTY()
	UAnimSequence* AnimAttack = nullptr;

	UPROPERTY()
	UAnimSequence* AnimMove = nullptr;

	UPROPERTY()
	UAnimSequence* AnimDeath = nullptr;

	UPROPERTY()
	UAnimSequence* AnimHit = nullptr;

	UPROPERTY()
	UAnimSequence* AnimSkill = nullptr;

	/** Consolidacao FASE 3: clipes originais adicionais de player.bmd (284 acoes; 18 carregados). */
	UPROPERTY() UAnimSequence* AnimWalk = nullptr;      // Act01 PlayerWalkSword (17)
	UPROPERTY() UAnimSequence* AnimRun = nullptr;       // Act06 PlayerRunSword (26)
	UPROPERTY() UAnimSequence* AnimAttack2 = nullptr;   // Act07 PlayerAttackSwordRight2 (40)
	UPROPERTY() UAnimSequence* AnimAttack3 = nullptr;   // Act08 PlayerAttackSwordLeft1 (41)
	UPROPERTY() UAnimSequence* AnimAttack4 = nullptr;   // Act09 PlayerAttackSwordLeft2 (42)
	UPROPERTY() UAnimSequence* AnimSkill2 = nullptr;    // Act10 PlayerAttackSkillSword2 (61)
	UPROPERTY() UAnimSequence* AnimTwoHandIdle = nullptr;   // Act11 PlayerStopTwoHandSword (5)
	UPROPERTY() UAnimSequence* AnimTwoHandWalk = nullptr;   // Act12 PlayerWalkTwoHandSword (18)
	UPROPERTY() UAnimSequence* AnimTwoHandRun = nullptr;    // Act13 PlayerRunTwoHandSword (28)
	UPROPERTY() UAnimSequence* AnimTwoHandAttack = nullptr; // Act14 PlayerAttackTwoHandSword1 (43)
	UPROPERTY() UAnimSequence* AnimTwoHandSkill = nullptr;  // Act15 PlayerAttackSkillWheel (65)
	UPROPERTY() UAnimSequence* AnimTwoHandAttack2 = nullptr;// Act16 PlayerAttackTwoHandSword2 (44)
	UPROPERTY() UAnimSequence* AnimTwoHandAttack3 = nullptr;// Act17 PlayerAttackTwoHandSword3 (45)

	FGuid PlayerId;
	double DebugClockOverride = -1.0;
	bool bPlayerDead = false;
	double RespawnAtTime = -1.0;
	int32 DeathCount = 0;
	int32 PvpKillCount = 0;
	FString LastPvpKillResult;
	int64 LastAppliedServerZen = -1; // UE-CP-113: ultimo Zen sincronizado do GameServer para a carteira
	FVector RespawnPoint = FVector::ZeroVector;
	bool bRespawnPointSet = false;
	int32 LastDamageDealt = 0;
	int32 LastDamageReceived = 0;
	int32 TotalDamageDealt = 0;
	int32 TotalDamageReceived = 0;
	double LastDamageTime = -100.0;
	double LastCombatTime = -100.0;
	double LevelUpLightEndTime = -1.0;
	float LevelUpLightIntensity = 0.f;
	EAoaAnimState AnimState = EAoaAnimState::Idle;
	bool bTempAnimActive = false;
	double TempAnimEndTime = 0.0;
	int32 AttackVariant = 0;
	bool bWalkMode = false;
	bool bUsingWalkClip = false;
	FString CurrentClipName;
	// PlayerHero (Consolidacao): esqueleto/acoes originais player.bmd + corpo base set 01 + pecas set 102.
	// Bounds de bind pose (base+equip): x -50.7..50.7, y -26.9..34.6, z -8.6..206.1 cm.
	// Malha com yaw -90 (frente +Y local -> +X do ator): offset centraliza e apoia os pes em z=-88 (capsule half-height 88).
	FVector MeshBaseOffset = FVector(-3.85f, 0.f, -79.4f);

	// throttle do log de camera (R03-F): somente mudanca de estado ou 1 linha por segundo
	int32 LookUpCallCount = 0;
	int32 LookUpLogCount = 0;
	double LookUpWindowStart = -1.0;
	bool bLastLookUpAllowed = true;
	double LookUpSuppressed = 0.0;

	// Bindings (WASD/mouse: camera livre; clique esquerdo: movimentacao/interacao)
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Value);
	void LookUp(float Value);
	void MoveFreeCamUp(float Value);
	void MoveFreeCamZoom(float Value);
	void ToggleWalkMode();

	EAoaCameraMode CameraMode = EAoaCameraMode::Follow;
	FVector FreeCamLocation = FVector::ZeroVector;
	FRotator FreeCamRotation = FRotator::ZeroRotator;
	FVector FreeCamMoveInput = FVector::ZeroVector;

	// Camera confirmada (FollowCustom): offset em espaco do mundo relativo ao ator + rotacao preservada.
	FVector CustomCamOffset = FVector::ZeroVector;
	FRotator CustomCamRotation = FRotator::ZeroRotator;
	FVector CustomCamSafeLocation = FVector::ZeroVector;
	bool bCustomCamInitialized = false;
	bool bCustomCamColliding = false;

	// Movimentacao por clique (segue PathPoints do NavMesh sem teletransporte).
	TArray<FVector> ClickPathPoints;
	int32 ClickPathIndex = 0;
	bool bClickMoving = false;
	FVector ClickDestination = FVector::ZeroVector;
	FVector ClickPrevLocation = FVector::ZeroVector;
	bool bHasClickPrev = false;
	float ClickAcceptanceRadius = 35.f;
	// U13: desvio de obstaculos no clique-para-mover (steering lateral + deteccao de travamento + repath NavMesh)
	float ClickAvoidSide = 0.f;        // -1 / +1 (lado escolhido para contornar)
	float ClickAvoidTimer = 0.f;       // tempo restante de desvio lateral
	float ClickStuckTimer = 0.f;       // tempo sem progresso minimo
	FVector ClickStuckAnchor = FVector::ZeroVector;
	float ClickRepathCooldown = 0.f;
	int32 ClickRepathCount = 0;
	/** P-UE-43 (CP-047): nas transicoes do Mundo Aberto (fora do NavMesh local) o clique segue em linha reta com desvio de obstaculos. */
	bool bClickDirectFallback = false;
	float SweepClickObstacle(const FVector& Dir, float Range, const FCollisionQueryParams& Params) const;
	FVector ComputeClickSteerDirection(const FVector& BaseDir, float DeltaSeconds);
	bool RebuildClickPathToDestination();

	bool IsAnyOverlayOpen() const;
	void PresentPanel(UUserWidget* Widget, int32 ZOrder);
	void QuickSaveAction();
	void QuickLoadAction();
	void ApplyFollowCustomCamera(float DeltaSeconds, bool bSnap = false);
	void TickClickMovement(float DeltaSeconds);
	FString ProcessClickAtScreenPosition(float ScreenX, float ScreenY);
	bool IsPointerOverUi() const;
	bool IsScreenPositionOverUi(float ScreenX, float ScreenY) const;
	static float GetClipDuration(const UAnimSequence* Clip);

	// Mundo Aberto (P-UE-44): bloqueia a travessia direta entre nucleos cujo portao exige nivel/quest nao cumprido.
	void UpdateWorldGateTravel();
	FVector LastGateValidLocation = FVector::ZeroVector;
	FName LastGateNode;
	bool bGateTrackingInit = false;
	double NextGateBlockToastTime = 0.0;

	bool bSuppressEquipmentSync = false;
	void HandleEquipmentChanged();
	void RefreshEquipmentVisuals();
	void UpdatePreviewCapture();
	void PlayAnimState(EAoaAnimState NewState, bool bTemporary = false, float Duration = 0.f);
	void PlayClip(UAnimSequence* Clip, bool bLoop);
	void HandleAttackExecuted(const FAoaCombatResult& Result);
	void HandleHitImpact(AActor* Target, const FAoaCombatResult& Result);
	void HandleDeathEvent(AActor* DeadActor);
	void HandlePlayerDamaged(int32 Delta, int32 NewHP);
	void HandlePlayerDeath(UAoaAttributeComponent* Victim);
	void HandleLevelUp(int32 NewLevel);
	void ApplyLevelBaseAttributes(bool bRefillVitals);
	void SpawnLevelUpVisual();
	double GetNowSeconds() const;
	AAoaMerchantActor* FindNearestMerchant(float MaxDistance = 600.f) const;
	class AAoaEnemyActor* FindNearestLivingEnemy() const;
	AAoaEnemyActor* ResolveCombatTarget(FName SkillId) const;
};
