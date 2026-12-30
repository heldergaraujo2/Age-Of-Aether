#include "UI/AoaClientLobbyWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Foundation/AoaGameMode.h"
#include "Persistence/AoaSaveSubsystem.h"
#include "Social/AoaSocialComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Items/AoaWalletComponent.h"
#include "World/AoaOriginalMapLibrary.h"
#include "SelectChar/AoaSelectCharFlowSubsystem.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CapsuleComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor KLobGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KLobText(0.93f, 0.90f, 0.82f, 1.f);
	const FLinearColor KLobLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KLobErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KLobOk(0.52f, 0.92f, 0.58f, 1.f);
}

void UAoaClientLobbyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildRoot();
	BindGameClient();
}

void UAoaClientLobbyWidget::NativeDestruct()
{
	if (GameClient) { GameClient->OnEvent.RemoveAll(this); }
	Super::NativeDestruct();
}

void UAoaClientLobbyWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	// Sem atualizacao destrutiva durante digitacao; apenas mantem o widget vivo.
}

void UAoaClientLobbyWidget::BindGameClient()
{
	UWorld* W = GetWorld();
	if (!W) { return; }
	UAoaGameClientSubsystem* Client = W->GetSubsystem<UAoaGameClientSubsystem>();
	if (Client && Client != GameClient)
	{
		if (GameClient) { GameClient->OnEvent.RemoveAll(this); }
		GameClient = Client;
	}
	if (GameClient)
	{
		GameClient->OnEvent.RemoveAll(this);
		GameClient->OnEvent.AddUObject(this, &UAoaClientLobbyWidget::HandleGameClientEvent);
	}
}

void UAoaClientLobbyWidget::SetContext(AAoaCharacter* InChar, AAoaGameMode* InGameMode)
{
	OwnerChar = InChar;
	OwnerGameMode = InGameMode;
	BindGameClient();
	LoadProfiles();
	RefreshSlotSummaries();
	if (Account.IsEmpty()) { Account = SavedAccount; }
	RefreshStage();
}

void UAoaClientLobbyWidget::BuildRoot()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("LobbyScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("LobbyDesign"));
	Design->SetWidthOverride(2560.f);
	Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("LobbyCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill);
	InnerScale->SetStretchDirection(EStretchDirection::Both);
	Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth);
	InnerDesign->SetHeightOverride(DesignHeight);
	InnerScale->AddChild(InnerDesign);
	InnerDesign->AddChild(RootCanvas);
	bBuilt = true;
}

void UAoaClientLobbyWidget::ClearStage()
{
	if (RootCanvas)
	{
		RootCanvas->ClearChildren();
	}
	AccountInput = nullptr;
	PasswordInput = nullptr;
	CreateNameInput = nullptr;
	FeedbackText = nullptr;
}

void UAoaClientLobbyWidget::RefreshStage()
{
	if (!RootCanvas) { BuildRoot(); }
	if (!RootCanvas) { return; }
	ClearStage();
	switch (Stage)
	{
	case EAoaLobbyStage::Title: BuildTitle(); break;
	case EAoaLobbyStage::ServerList: BuildServerList(); break;
	case EAoaLobbyStage::Login: BuildLogin(); break;
	case EAoaLobbyStage::CharacterSelect: BuildCharacterSelect(); break;
	case EAoaLobbyStage::CreateCharacter: BuildCreateCharacter(); break;
	default: BuildTitle(); break;
	}
}

FString UAoaClientLobbyWidget::StageToString(EAoaLobbyStage InStage) const
{
	switch (InStage)
	{
	case EAoaLobbyStage::Title: return TEXT("Title");
	case EAoaLobbyStage::ServerList: return TEXT("ServerList");
	case EAoaLobbyStage::Login: return TEXT("Login");
	case EAoaLobbyStage::CharacterSelect: return TEXT("CharacterSelect");
	case EAoaLobbyStage::CreateCharacter: return TEXT("CreateCharacter");
	default: return TEXT("Unknown");
	}
}

FString UAoaClientLobbyWidget::GetStageName() const { return StageToString(Stage); }

void UAoaClientLobbyWidget::SetStage(EAoaLobbyStage NewStage)
{
	Stage = NewStage;
	Feedback.Empty();
	bFeedbackError = false;
	bDeleteConfirm = false;
	RefreshSlotSummaries();
	RefreshStage();
}

void UAoaClientLobbyWidget::AddBackdrop(const FString& LegacyBackdrop, const FLinearColor& Tint, float DarkAlpha)
{
	UTexture2D* Bg = AoaClientUi::LoadLegacy(LegacyBackdrop);
	AoaClientUi::AddImage(WidgetTree, RootCanvas, Bg, FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight), Tint);
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight), FLinearColor(0.f, 0.f, 0.f, DarkAlpha));
	// vinheta superior/inferior para leitura de texto
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(0.f, 0.f), FVector2D(DesignWidth, 90.f), FLinearColor(0.f, 0.f, 0.f, 0.42f));
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(0.f, DesignHeight - 70.f), FVector2D(DesignWidth, 70.f), FLinearColor(0.f, 0.f, 0.f, 0.58f));
}

void UAoaClientLobbyWidget::AddLogo(const FVector2D& Pos, const FVector2D& Size, float Opacity)
{
	UTexture2D* Logo = AoaClientUi::LoadLegacy(TEXT("Logo_MU_logo"));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, Logo, Pos, Size, FLinearColor(1.f, 1.f, 1.f, Opacity));
}

void UAoaClientLobbyWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg;
	bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KLobErr : KLobOk));
	}
}

void UAoaClientLobbyWidget::ShowStage(EAoaLobbyStage NewStage, const FString& Msg, bool bError)
{
	Stage = NewStage;
	Feedback = Msg;
	bFeedbackError = bError;
	bDeleteConfirm = false;
	RefreshSlotSummaries();
	RefreshStage();
}

// ---------------------------------------------------------------- persistencia local de perfis
UAoaSaveSubsystem* UAoaClientLobbyWidget::GetSave() const
{
	UWorld* W = GetWorld();
	return W ? W->GetSubsystem<UAoaSaveSubsystem>() : nullptr;
}

FString UAoaClientLobbyWidget::GetSaveDir() const
{
	if (UAoaSaveSubsystem* Save = GetSave()) { return Save->GetSaveDirectory(); }
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"));
}

FString UAoaClientLobbyWidget::GetProfilesPath() const
{
	return FPaths::Combine(GetSaveDir(), TEXT("lobby_profiles.json"));
}

void UAoaClientLobbyWidget::LoadProfiles()
{
	Profiles.Reset();
	SavedAccount.Empty();
	FString Raw;
	if (!FFileHelper::LoadFileToString(Raw, *GetProfilesPath())) { return; }
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
	Root->TryGetStringField(TEXT("account"), SavedAccount);
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (Root->TryGetArrayField(TEXT("characters"), Arr) && Arr)
	{
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
			if (!O.IsValid()) { continue; }
			FProfile P;
			O->TryGetStringField(TEXT("slot"), P.Slot);
			O->TryGetStringField(TEXT("name"), P.Name);
			O->TryGetStringField(TEXT("class"), P.ClassName);
			O->TryGetStringField(TEXT("createdAt"), P.CreatedAt);
			if (!P.Slot.IsEmpty()) { Profiles.Add(MoveTemp(P)); }
		}
	}
}

void UAoaClientLobbyWidget::SaveProfiles()
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("account"), Account.IsEmpty() ? SavedAccount : Account);
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FProfile& P : Profiles)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("slot"), P.Slot);
		O->SetStringField(TEXT("name"), P.Name);
		O->SetStringField(TEXT("class"), P.ClassName);
		O->SetStringField(TEXT("createdAt"), P.CreatedAt);
		Arr.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("characters"), Arr);
	FString Out;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(Root, Writer);
	const FString Path = GetProfilesPath();
	FFileHelper::SaveStringToFile(Out, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	SavedAccount = Account.IsEmpty() ? SavedAccount : Account;
}

int32 UAoaClientLobbyWidget::FindProfileIndex(const FString& SlotName) const
{
	for (int32 i = 0; i < Profiles.Num(); ++i)
	{
		if (Profiles[i].Slot.Equals(SlotName, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

bool UAoaClientLobbyWidget::ReadSaveSummary(const FString& SlotName, FString& OutName, int32& OutLevel) const
{
	OutName.Empty();
	OutLevel = 1;
	UAoaSaveSubsystem* Save = GetSave();
	if (!Save || !Save->DoesSaveExist(SlotName)) { return false; }
	FString Raw;
	if (!FFileHelper::LoadFileToString(Raw, *Save->GetSlotPath(SlotName))) { return false; }
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return false; }
	const TSharedPtr<FJsonObject>* Prog = nullptr;
	if (Root->TryGetObjectField(TEXT("progression"), Prog) && Prog && Prog->IsValid())
	{
		double Lv = 1.0;
		if ((*Prog)->TryGetNumberField(TEXT("level"), Lv)) { OutLevel = FMath::Max(1, FMath::RoundToInt(Lv)); }
	}
	const TSharedPtr<FJsonObject>* Soc = nullptr;
	if (Root->TryGetObjectField(TEXT("social"), Soc) && Soc && Soc->IsValid())
	{
		(*Soc)->TryGetStringField(TEXT("playerName"), OutName);
	}
	return true;
}

void UAoaClientLobbyWidget::RefreshSlotSummaries()
{
	if (bServerMode && GameClient)
	{
		SlotFilled.Init(false, 8);
		SlotNames.Init(FString(), 8);
		SlotClasses.Init(FString(), 8);
		SlotLevels.Init(1, 8);
		for (const FAoaClientCharacterInfo& C : GameClient->GetCharacters())
		{
			if (C.Slot < 0 || C.Slot >= 8) { continue; }
			SlotFilled[C.Slot] = true;
			SlotNames[C.Slot] = C.Name;
			SlotClasses[C.Slot] = ServerClassDisplayName(C.Class);
			SlotLevels[C.Slot] = FMath::Max(1, C.Level);
		}
		if (!SlotFilled.IsValidIndex(SelectedSlot) || !SlotFilled[SelectedSlot])
		{
			bool bFound = false;
			for (int32 i = 0; i < 8; ++i) { if (SlotFilled[i]) { SelectedSlot = i; bFound = true; break; } }
			if (!bFound) { SelectedSlot = 0; }
		}
		return;
	}
	UAoaSaveSubsystem* Save = GetSave();
	SlotFilled.Init(false, 8);
	SlotNames.Init(FString(), 8);
	SlotClasses.Init(FString(), 8);
	SlotLevels.Init(1, 8);
	for (int32 i = 0; i < 8; ++i)
	{
		const FString SlotName = FString::Printf(TEXT("char_%d"), i + 1);
		const int32 PIdx = FindProfileIndex(SlotName);
		const bool bHasSave = Save && Save->DoesSaveExist(SlotName);
		const bool bHasProfile = PIdx != INDEX_NONE;
		if (!bHasSave && !bHasProfile) { continue; }
		SlotFilled[i] = true;
		FString SaveName; int32 SaveLevel = 1;
		const bool bRead = bHasSave && ReadSaveSummary(SlotName, SaveName, SaveLevel);
		if (bHasProfile)
		{
			SlotNames[i] = Profiles[PIdx].Name;
			SlotClasses[i] = Profiles[PIdx].ClassName.IsEmpty() ? TEXT("Dark Knight") : Profiles[PIdx].ClassName;
		}
		else
		{
			SlotNames[i] = SaveName.IsEmpty() ? TEXT("Aventureiro") : SaveName;
			SlotClasses[i] = TEXT("Dark Knight");
		}
		SlotLevels[i] = bRead ? SaveLevel : 1;
	}
	if (!SlotFilled.IsValidIndex(SelectedSlot) || !SlotFilled[SelectedSlot])
	{
		int32 FirstFilled = INDEX_NONE;
		for (int32 i = 0; i < SlotFilled.Num(); ++i) { if (SlotFilled[i]) { FirstFilled = i; break; } }
		if (FirstFilled != INDEX_NONE) { SelectedSlot = FirstFilled; }
	}
}

FString UAoaClientLobbyWidget::SanitizeCharacterName(const FString& Raw) const
{
	const FString T = Raw.TrimStartAndEnd();
	if (T.Len() < 2 || T.Len() > 14) { return FString(); }
	for (TCHAR C : T)
	{
		if (!(FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-'))) { return FString(); }
	}
	return T;
}

int32 UAoaClientLobbyWidget::ClassIndexFromName(const FString& ClassName) const
{
	for (int32 i = 0; i < AoaClientUi::ClassCount(); ++i)
	{
		if (AoaClientUi::ClassDisplayName(i).Equals(ClassName, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

// ---------------------------------------------------------------- API / acoes
void UAoaClientLobbyWidget::DevStart() { ShowStage(EAoaLobbyStage::ServerList); }
void UAoaClientLobbyWidget::DevOpenLogin() { ShowStage(EAoaLobbyStage::Login); }

bool UAoaClientLobbyWidget::DevLogin(const FString& InAccount, const FString& Password)
{
	const FString Acc = InAccount.TrimStartAndEnd();
	if (Acc.Len() < 3) { SetFeedback(TEXT("Conta invalida: informe ao menos 3 caracteres."), true); return false; }
	if (Password.Len() < 1) { SetFeedback(TEXT("Informe a senha."), true); return false; }
	Account = Acc;
	SavedAccount = Acc;
	if (!GameClient) { BindGameClient(); }
	if (GameClient)
	{
		if (GameClient->RequestLogin(Acc, Password))
		{
			bServerPending = true;
			PendingAction = TEXT("login");
			PendingPassword = Password;
			SetFeedback(TEXT("Autenticando no GameServer (F1 01)..."), false);
			return true;
		}
		// GameServer indisponivel: mantem o modo local/offline
		bServerMode = false;
		PendingPassword.Empty();
		PendingAction.Empty();
		bServerPending = false;
		SetFeedback(FString::Printf(TEXT("GameServer offline (%s). Entrando em modo local."), *GameClient->GetLastError()), true);
	}
	SaveProfiles();
	LoadProfiles();
	RefreshSlotSummaries();
	SelectedSlot = 0;
	for (int32 i = 0; i < SlotFilled.Num(); ++i) { if (SlotFilled[i]) { SelectedSlot = i; break; } }
	ShowStage(EAoaLobbyStage::CharacterSelect, FString::Printf(TEXT("Conectado ao servidor local como %s."), *Account), false);
	return true;
}

int32 UAoaClientLobbyWidget::LobbyClassToServerClass(int32 LobbyClassIndex) const
{
	// Lobby: 0 Dark Knight, 1 Dark Wizard, 2 Fairy Elf, 3 MG, 4 DL, 5 Summoner, 6 RF
	// Servidor (DefaultClassInfo): 0 DW, 1 DK, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF
	switch (LobbyClassIndex)
	{
	case 0: return 1;
	case 1: return 0;
	default: return LobbyClassIndex;
	}
}

FString UAoaClientLobbyWidget::ServerClassDisplayName(int32 ServerClass) const
{
	switch (ServerClass)
	{
	case 0: return TEXT("Dark Wizard");
	case 1: return TEXT("Dark Knight");
	case 2: return TEXT("Fairy Elf");
	case 3: return TEXT("Magic Gladiator");
	case 4: return TEXT("Dark Lord");
	case 5: return TEXT("Summoner");
	case 6: return TEXT("Rage Fighter");
	default: return TEXT("Dark Knight");
	}
}

FString UAoaClientLobbyWidget::ServerCreateErrorText(int32 Result) const
{
	switch (Result)
	{
	case 1: return TEXT("Nome invalido no servidor: use 2 a 14 letras/numeros.");
	case 2: return TEXT("Espaco ocupado no servidor.");
	case 3: return TEXT("Classe invalida no servidor.");
	case 4: return TEXT("Sessao nao autenticada no servidor.");
	case 5: return TEXT("Espaco de personagem invalido.");
	case 6: return TEXT("Ja existe personagem com esse nome no servidor.");
	default: return FString::Printf(TEXT("Servidor recusou a criacao (codigo %d)."), Result);
	}
}

FString UAoaClientLobbyWidget::ServerDeleteErrorText(int32 Result) const
{
	switch (Result)
	{
	case 1: return TEXT("Personagem nao encontrado no servidor.");
	case 4: return TEXT("Sessao nao autenticada no servidor.");
	default: return FString::Printf(TEXT("Servidor recusou a exclusao (codigo %d)."), Result);
	}
}

void UAoaClientLobbyWidget::RefreshFromServerCharacters()
{
	if (!GameClient) { return; }
	RefreshSlotSummaries();
	if (SelectedSlot < 0 || SelectedSlot >= 8) { SelectedSlot = 0; }
}

void UAoaClientLobbyWidget::HandleGameClientEvent(EAoaGameClientEvent Event, int32 Result)
{
	if (Event == EAoaGameClientEvent::CharList)
	{
		if (PendingAction == TEXT("charlist_after_login"))
		{
			bServerPending = false; PendingAction.Empty();
			bServerMode = true;
			if (Result != 0)
			{
				SetFeedback(FString::Printf(TEXT("O GameServer recusou a lista de personagens (codigo %d)."), Result), true);
				RefreshStage();
				return;
			}
			// Astrario CP-122: after the real account login succeeds, open the dedicated frontend level.
			// The Astrarium controller requests the fresh list + visual projection while the scene is shown.
			UWorld* W = GetWorld();
			UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
			UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
			if (!Flow)
			{
				SetFeedback(TEXT("Subsistema de sessao do Astrario indisponivel."), true);
				RefreshStage();
				return;
			}
			Flow->BeginAccountSession(Account, PendingPassword);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: login autenticado; abrindo L_SelectChar_Astrarium conta=%s gen=%d"), *Account, Flow->GetGeneration());
			UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/AgeOfAether/World/L_SelectChar_Astrarium")), true);
		}
		else if (PendingAction == TEXT("charlist_after_create"))
		{
			bServerPending = false; PendingAction.Empty();
			SelectedSlot = FMath::Clamp(PendingSlot, 0, 7);
			RefreshFromServerCharacters();
			ShowStage(EAoaLobbyStage::CharacterSelect, FString::Printf(TEXT("Personagem %s (%s) criado no GameServer."), *PendingName, *PendingClassName), false);
		}
		else if (PendingAction == TEXT("charlist_after_delete"))
		{
			bServerPending = false; PendingAction.Empty();
			bDeleteConfirm = false;
			if (Result == 0)
			{
				RefreshFromServerCharacters();
				SetFeedback(FString::Printf(TEXT("Personagem %s excluido no GameServer."), *PendingName), false);
			}
			else
			{
				SetFeedback(ServerDeleteErrorText(Result), true);
			}
			RefreshStage();
		}
		return;
	}
	if (Event == EAoaGameClientEvent::Login && PendingAction == TEXT("login"))
	{
		bServerPending = false; PendingAction.Empty();
		if (Result == 0)
		{
			bServerMode = true;
			bServerPending = true;
			PendingAction = TEXT("charlist_after_login");
			if (GameClient && GameClient->RequestCharList())
			{
				SetFeedback(TEXT("Autenticado no GameServer. Carregando personagens..."), false);
			}
			else
			{
				bServerPending = false; PendingAction.Empty();
				SetFeedback(TEXT("Falha ao pedir a lista de personagens ao GameServer."), true);
				RefreshStage();
			}
		}
		else
		{
			bServerMode = false;
			SetFeedback(Result == 1 ? TEXT("Conta ou senha invalidos no GameServer (conta padrao: teste / teste).") : TEXT("Informe conta e senha."), true);
			RefreshStage();
		}
		return;
	}
	if (Event == EAoaGameClientEvent::CreateChar && PendingAction == TEXT("create"))
	{
		bServerPending = false;
		if (Result == 0)
		{
			bServerPending = true;
			PendingAction = TEXT("charlist_after_create");
			if (GameClient) { GameClient->RequestCharList(); }
		}
		else
		{
			PendingAction.Empty();
			SetFeedback(ServerCreateErrorText(Result), true);
			RefreshStage();
		}
		return;
	}
	if (Event == EAoaGameClientEvent::DeleteChar && PendingAction == TEXT("delete"))
	{
		bServerPending = false;
		if (Result == 0)
		{
			bServerPending = true;
			PendingAction = TEXT("charlist_after_delete");
			if (GameClient) { GameClient->RequestCharList(); }
		}
		else
		{
			PendingAction.Empty();
			bDeleteConfirm = false;
			SetFeedback(ServerDeleteErrorText(Result), true);
			RefreshStage();
		}
		return;
	}
	if (Event == EAoaGameClientEvent::SelectChar && PendingAction == TEXT("select"))
	{
		bServerPending = false; PendingAction.Empty();
		if (Result == 0 && GameClient)
		{
			const FAoaClientEnterInfo Info = GameClient->GetEnterInfo();
			if (ApplyServerCharacterToPlayer(Info) && OwnerGameMode)
			{
				OwnerGameMode->CloseLobbyAndEnterWorld(FString::Printf(TEXT("char_%d"), Info.Slot + 1));
				return;
			}
			SetFeedback(TEXT("Falha ao aplicar os dados do personagem no mundo."), true);
			RefreshStage();
		}
		else
		{
			SetFeedback(FString::Printf(TEXT("O GameServer recusou a selecao do personagem (codigo %d)."), Result), true);
			RefreshStage();
		}
		return;
	}
	if (Event == EAoaGameClientEvent::Disconnected)
	{
		if (bServerPending)
		{
			bServerPending = false; PendingAction.Empty();
			SetFeedback(TEXT("Conexao com o GameServer encerrada."), true);
			RefreshStage();
		}
	}
}

bool UAoaClientLobbyWidget::ApplyServerCharacterToPlayer(const FAoaClientEnterInfo& Info)
{
	return AoaSelectCharRules::ApplyEnterInfoToPlayer(OwnerChar, Info);
}

void UAoaClientLobbyWidget::SetExternalFeedback(const FString& Msg, bool bError)
{
	SetFeedback(Msg, bError);
}

void UAoaClientLobbyWidget::DevSetNextSelectCharFault(const FString& Fault)
{
	UWorld* W = GetWorld();
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	if (UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr)
	{
		Flow->SetDevFault(Fault);
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: falha de teste do Astrario armada: %s"), *Fault);
	}
}

bool UAoaClientLobbyWidget::DevSelectSlot(int32 Index)
{
	if (Index < 0 || Index >= 8) { return false; }
	SelectedSlot = Index;
	RefreshSlotSummaries();
	RefreshStage();
	return true;
}

void UAoaClientLobbyWidget::DevSetCreateClass(int32 ClassIndex)
{
	SelectedClass = FMath::Clamp(ClassIndex, 0, AoaClientUi::ClassCount() - 1);
	RefreshStage();
}

bool UAoaClientLobbyWidget::DevCreateCharacter(const FString& RawName, const FString& ClassName)
{
	RefreshSlotSummaries();
	const FString Name = SanitizeCharacterName(RawName);
	if (Name.IsEmpty()) { SetFeedback(TEXT("Nome invalido: use 2 a 14 letras/numeros (sem espacos)."), true); return false; }
	const int32 Cls = ClassIndexFromName(ClassName);
	if (Cls == INDEX_NONE) { SetFeedback(TEXT("Classe invalida."), true); return false; }
	if (bServerMode && GameClient)
	{
		// criacao real no GameServer (F3 01): escolhe o primeiro espaco livre informado pelo servidor
		int32 FreeSlot = INDEX_NONE;
		for (const FAoaClientCharacterInfo& C : GameClient->GetCharacters())
		{
			if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { SetFeedback(TEXT("Ja existe um personagem com esse nome no servidor."), true); return false; }
		}
		for (int32 i = 0; i < 8; ++i)
		{
			bool bUsed = false;
			for (const FAoaClientCharacterInfo& C : GameClient->GetCharacters()) { if (C.Slot == i) { bUsed = true; break; } }
			if (!bUsed) { FreeSlot = i; break; }
		}
		if (FreeSlot == INDEX_NONE) { SetFeedback(TEXT("Todos os 8 espacos de personagem estao ocupados no servidor."), true); return false; }
		PendingAction = TEXT("create");
		bServerPending = true;
		PendingSlot = FreeSlot;
		PendingClass = LobbyClassToServerClass(Cls);
		PendingName = Name;
		PendingClassName = ClassName;
		if (GameClient->RequestCreateChar(FreeSlot, PendingClass, Name))
		{
			SetFeedback(FString::Printf(TEXT("Criando personagem %s no GameServer (F3 01)..."), *Name), false);
			return false; // resposta assincrona em HandleGameClientEvent
		}
		PendingAction.Empty(); bServerPending = false;
		SetFeedback(FString::Printf(TEXT("Falha ao enviar criacao ao GameServer: %s"), *GameClient->GetLastError()), true);
		return false;
	}
	for (const FProfile& P : Profiles)
	{
		if (P.Name.Equals(Name, ESearchCase::IgnoreCase)) { SetFeedback(TEXT("Ja existe um personagem com esse nome."), true); return false; }
	}
	int32 FreeSlot = INDEX_NONE;
	UAoaSaveSubsystem* Save = GetSave();
	for (int32 i = 0; i < 8; ++i)
	{
		const FString SlotName = FString::Printf(TEXT("char_%d"), i + 1);
		const bool bSave = Save && Save->DoesSaveExist(SlotName);
		if (!SlotFilled[i] && !bSave && FindProfileIndex(SlotName) == INDEX_NONE) { FreeSlot = i; break; }
	}
	if (FreeSlot == INDEX_NONE) { SetFeedback(TEXT("Todos os 8 espacos de personagem estao ocupados."), true); return false; }
	FProfile P;
	P.Slot = FString::Printf(TEXT("char_%d"), FreeSlot + 1);
	P.Name = Name;
	P.ClassName = AoaClientUi::ClassDisplayName(Cls);
	P.CreatedAt = FDateTime::UtcNow().ToIso8601();
	Profiles.Add(P);
	SaveProfiles();
	SelectedSlot = FreeSlot;
	RefreshSlotSummaries();
	SetFeedback(FString::Printf(TEXT("Personagem %s (%s) criado em %s."), *Name, *P.ClassName, *P.Slot), false);
	return true;
}

bool UAoaClientLobbyWidget::DevDeleteSelectedCharacter()
{
	RefreshSlotSummaries();
	if (SelectedSlot < 0 || SelectedSlot >= 8 || !SlotFilled[SelectedSlot]) { SetFeedback(TEXT("Nenhum personagem selecionado para excluir."), true); return false; }
	if (bServerMode && GameClient)
	{
		FString CharName;
		bool bFound = false;
		for (const FAoaClientCharacterInfo& C : GameClient->GetCharacters())
		{
			if (C.Slot == SelectedSlot) { CharName = C.Name; bFound = true; break; }
		}
		if (!bFound) { SetFeedback(TEXT("Personagem nao encontrado na lista do servidor."), true); return false; }
		PendingAction = TEXT("delete");
		bServerPending = true;
		PendingSlot = SelectedSlot;
		PendingName = CharName;
		if (GameClient->RequestDeleteChar(SelectedSlot, CharName))
		{
			SetFeedback(FString::Printf(TEXT("Excluindo personagem %s no GameServer (F3 02)..."), *CharName), false);
			return false; // resposta assincrona
		}
		PendingAction.Empty(); bServerPending = false;
		SetFeedback(FString::Printf(TEXT("Falha ao enviar exclusao ao GameServer: %s"), *GameClient->GetLastError()), true);
		return false;
	}
	const FString SlotName = FString::Printf(TEXT("char_%d"), SelectedSlot + 1);
	if (UAoaSaveSubsystem* Save = GetSave())
	{
		if (Save->DoesSaveExist(SlotName)) { Save->DeleteSave(SlotName); }
	}
	Profiles.RemoveAll([&SlotName](const FProfile& P) { return P.Slot.Equals(SlotName, ESearchCase::IgnoreCase); });
	SaveProfiles();
	RefreshSlotSummaries();
	// escolhe o proximo preenchido, se houver
	SelectedSlot = 0;
	for (int32 i = 0; i < SlotFilled.Num(); ++i) { if (SlotFilled[i]) { SelectedSlot = i; break; } }
	bDeleteConfirm = false;
	SetFeedback(FString::Printf(TEXT("Personagem do espaco %s excluido."), *SlotName), false);
	RefreshStage();
	return true;
}

bool UAoaClientLobbyWidget::DevEnterSelectedSlot()
{
	RefreshSlotSummaries();
	if (!OwnerChar) { SetFeedback(TEXT("Personagem do jogador indisponivel."), true); return false; }
	if (SelectedSlot < 0 || SelectedSlot >= 8 || !SlotFilled[SelectedSlot]) { SetFeedback(TEXT("Selecione um personagem existente."), true); return false; }
	if (bServerMode && GameClient)
	{
		// selecao/entrada real no GameServer (F3 03): aplica dados do servidor em ApplyServerCharacterToPlayer
		PendingAction = TEXT("select");
		bServerPending = true;
		PendingSlot = SelectedSlot;
		if (GameClient->RequestSelectChar(SelectedSlot))
		{
			SetFeedback(TEXT("Entrando no mundo pelo GameServer (F3 03)..."), false);
			return false; // resposta assincrona
		}
		PendingAction.Empty(); bServerPending = false;
		SetFeedback(FString::Printf(TEXT("Falha ao enviar selecao ao GameServer: %s"), *GameClient->GetLastError()), true);
		return false;
	}
	const FString SlotName = FString::Printf(TEXT("char_%d"), SelectedSlot + 1);
	const int32 PIdx = FindProfileIndex(SlotName);
	const FString ProfileName = PIdx != INDEX_NONE ? Profiles[PIdx].Name : SlotNames[SelectedSlot];
	const FString ProfileClass = PIdx != INDEX_NONE ? Profiles[PIdx].ClassName : TEXT("Dark Knight");

	UAoaSaveSubsystem* Save = GetSave();
	bool bLoaded = false;
	if (Save && Save->DoesSaveExist(SlotName))
	{
		const FAoaSaveResult R = Save->LoadCharacter(OwnerChar, SlotName);
		bLoaded = R.bSuccess;
		if (!bLoaded) { SetFeedback(FString::Printf(TEXT("Falha ao carregar save: %s"), *R.Detail), true); return false; }
	}
	if (UAoaSocialComponent* Soc = OwnerChar->GetSocial())
	{
		if (!ProfileName.IsEmpty()) { Soc->SetPlayerName(ProfileName); }
	}
	if (!bLoaded && Save)
	{
		const FAoaSaveResult R = Save->SaveCharacter(OwnerChar, SlotName);
		if (!R.bSuccess)
		{
			SetFeedback(FString::Printf(TEXT("Falha ao criar save do personagem: %s"), *R.Detail), true);
			return false;
		}
	}
	if (PIdx == INDEX_NONE)
	{
		FProfile P;
		P.Slot = SlotName; P.Name = ProfileName; P.ClassName = ProfileClass; P.CreatedAt = FDateTime::UtcNow().ToIso8601();
		Profiles.Add(P);
		SaveProfiles();
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: entrando no mundo slot=%s nome=%s classe=%s loaded=%d"),
		*SlotName, *ProfileName, *ProfileClass, bLoaded ? 1 : 0);
	if (OwnerGameMode)
	{
		OwnerGameMode->CloseLobbyAndEnterWorld(SlotName);
	}
	return true;
}

FString UAoaClientLobbyWidget::DevGetState() const
{
	FString Slots;
	for (int32 i = 0; i < 8; ++i)
	{
		if (SlotFilled.IsValidIndex(i) && SlotFilled[i])
		{
			Slots += FString::Printf(TEXT("%s[%d]=%s/%s/Nv%d;"), i < 8 ? *FString::Printf(TEXT("char_%d"), i + 1) : TEXT(""), i, *SlotNames[i], *SlotClasses[i], SlotLevels[i]);
		}
	}
	FString ServerInfo;
	if (GameClient)
	{
		ServerInfo = FString::Printf(TEXT(" serverMode=%d serverChars=%d pending=%s session=%d"), bServerMode ? 1 : 0, GameClient->GetCharacters().Num(), *PendingAction, GameClient->GetSessionState());
	}
	return FString::Printf(TEXT("stage=%s account=%s selectedSlot=%d selectedClass=%d profiles=%d slots=%s feedback=%s%s"),
		*StageToString(Stage), *Account, SelectedSlot, SelectedClass, Profiles.Num(), *Slots, *Feedback, *ServerInfo);
}

void UAoaClientLobbyWidget::OnStartClicked() { DevStart(); }
void UAoaClientLobbyWidget::OnLoginOkClicked()
{
	const FString Acc = AccountInput ? AccountInput->GetText().ToString() : Account;
	const FString Pwd = PasswordInput ? PasswordInput->GetText().ToString() : FString();
	DevLogin(Acc, Pwd);
}
void UAoaClientLobbyWidget::OnLoginCancelClicked() { ShowStage(EAoaLobbyStage::ServerList); }
void UAoaClientLobbyWidget::OnCreateOkClicked()
{
	const FString Name = CreateNameInput ? CreateNameInput->GetText().ToString() : FString();
	if (DevCreateCharacter(Name, AoaClientUi::ClassDisplayName(SelectedClass)))
	{
		ShowStage(EAoaLobbyStage::CharacterSelect, Feedback, false);
	}
	else
	{
		RefreshStage(); // mantem o erro visivel
	}
}
void UAoaClientLobbyWidget::OnCreateCancelClicked() { ShowStage(EAoaLobbyStage::CharacterSelect); }
void UAoaClientLobbyWidget::OnConnectClicked() { DevEnterSelectedSlot(); }
void UAoaClientLobbyWidget::OnDeleteClicked()
{
	RefreshSlotSummaries();
	if (SelectedSlot < 0 || SelectedSlot >= 8 || !SlotFilled[SelectedSlot]) { SetFeedback(TEXT("Selecione um personagem para excluir."), true); return; }
	bDeleteConfirm = true;
	RefreshStage();
}
void UAoaClientLobbyWidget::OnConfirmDeleteYes() { DevDeleteSelectedCharacter(); }
void UAoaClientLobbyWidget::OnConfirmDeleteNo()
{
	bDeleteConfirm = false;
	RefreshStage();
}
void UAoaClientLobbyWidget::OnBackToTitle()
{
	Stage = EAoaLobbyStage::Title;
	Feedback.Empty();
	bDeleteConfirm = false;
	RefreshStage();
}
void UAoaClientLobbyWidget::OnCreditClicked()
{
	SetFeedback(TEXT("Age of Aether - Cliente Original OGOCX Season 6 | Interface classica do acervo autorizado (OZT/OZJ + OGOCX HD)."), false);
}

// ---------------------------------------------------------------- telas
void UAoaClientLobbyWidget::BuildTitle()
{
	AddBackdrop(TEXT("lo_back_im01"), FLinearColor(0.58f, 0.58f, 0.72f, 1.f), 0.38f);
	AddLogo(FVector2D(384.f, 54.f), FVector2D(512.f, 256.f), 1.f);

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("AGE OF AETHER  ·  SEASON 6  ·  CLIENTE ORIGINAL"), FVector2D(140.f, 318.f), FVector2D(1000.f, 30.f), KLobGold, 20, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Servidor local  ·  Mapas e personagens do projeto Unreal"), FVector2D(140.f, 350.f), FVector2D(1000.f, 24.f), KLobLabel, 12, false, ETextJustify::Center);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("CONECTAR"), FVector2D(540.f, 404.f), FVector2D(200.f, 54.f), [this]() { OnStartClicked(); }, TEXT("aba"), 16, KLobGold);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(240.f, 500.f), FVector2D(800.f, 40.f), bFeedbackError ? KLobErr : KLobOk, 12, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Menu"), FVector2D(20.f, 660.f), FVector2D(110.f, 38.f), [this]() { OnCreditClicked(); }, TEXT("aba"), 12);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Credit"), FVector2D(1150.f, 660.f), FVector2D(110.f, 38.f), [this]() { OnCreditClicked(); }, TEXT("aba"), 12);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Ver 1.04e"), FVector2D(22.f, 692.f), FVector2D(160.f, 20.f), KLobLabel, 10);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Age of Aether · Cliente original OGOCX Season 6 · Todos os direitos reservados"), FVector2D(240.f, 692.f), FVector2D(800.f, 20.f), KLobLabel, 10, false, ETextJustify::Center);
}

void UAoaClientLobbyWidget::BuildServerList()
{
	AddBackdrop(TEXT("lo_back_im01"), FLinearColor(0.58f, 0.58f, 0.72f, 1.f), 0.42f);
	AddLogo(FVector2D(480.f, 18.f), FVector2D(320.f, 160.f), 0.96f);

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("SELECIONE O SERVIDOR"), FVector2D(340.f, 188.f), FVector2D(600.f, 30.f), KLobGold, 22, true, ETextJustify::Center);
	AoaClientUi::AddPanel(WidgetTree, RootCanvas, FVector2D(330.f, 228.f), FVector2D(620.f, 232.f), true, 0.92f);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Servidores disponiveis (conexao local / offline)"), FVector2D(350.f, 238.f), FVector2D(580.f, 22.f), KLobLabel, 11, false, ETextJustify::Center);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("MuEMU.pl (Gold) Server  -  Age of Aether Season 6"), FVector2D(360.f, 274.f), FVector2D(560.f, 48.f), [this]() { DevOpenLogin(); }, TEXT("aba"), 13, KLobGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Servidor Dos Lixo  -  Testes locais"), FVector2D(360.f, 332.f), FVector2D(560.f, 48.f), [this]() { DevOpenLogin(); }, TEXT("aba"), 13, KLobText);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("ONLINE  ·  local"), FVector2D(920.f, 276.f), FVector2D(120.f, 20.f), KLobOk, 10);

	if (!Feedback.IsEmpty())
	{
		FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(300.f, 480.f), FVector2D(680.f, 28.f), bFeedbackError ? KLobErr : KLobOk, 12, false, ETextJustify::Center);
	}
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Voltar"), FVector2D(20.f, 660.f), FVector2D(110.f, 38.f), [this]() { OnBackToTitle(); }, TEXT("aba"), 12);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Ver 1.04e"), FVector2D(22.f, 692.f), FVector2D(160.f, 20.f), KLobLabel, 10);
}

void UAoaClientLobbyWidget::BuildLogin()
{
	AddBackdrop(TEXT("lo_back_im01"), FLinearColor(0.52f, 0.52f, 0.68f, 1.f), 0.48f);
	AddLogo(FVector2D(520.f, 10.f), FVector2D(240.f, 120.f), 0.9f);

	// moldura classica de login (329x245) com cabecalho MU ONLINE
	AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadLegacy(TEXT("login_back")), FVector2D(405.f, 132.f), FVector2D(470.f, 350.f));
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("[Age of Aether - Season 6 - Servidor Local]"), FVector2D(445.f, 214.f), FVector2D(390.f, 22.f), KLobGold, 12, true, ETextJustify::Center);

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Account"), FVector2D(450.f, 266.f), FVector2D(80.f, 22.f), KLobText, 12, false, ETextJustify::Left);
	AccountInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(540.f, 260.f), FVector2D(290.f, 32.f), TEXT("conta"), Account.IsEmpty() ? TEXT("conta_local") : Account, false);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Password"), FVector2D(450.f, 312.f), FVector2D(84.f, 22.f), KLobText, 12, false, ETextJustify::Left);
	PasswordInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(540.f, 306.f), FVector2D(290.f, 32.f), TEXT("senha"), FString(), true);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback.IsEmpty() ? TEXT("Conexao local: qualquer conta e senha sao aceitas neste modo offline.") : Feedback,
		FVector2D(440.f, 352.f), FVector2D(400.f, 34.f), bFeedbackError ? KLobErr : KLobLabel, 10, false, ETextJustify::Center, true);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("OK"), FVector2D(530.f, 404.f), FVector2D(100.f, 40.f), [this]() { OnLoginOkClicked(); }, TEXT("aba"), 14, KLobGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Cancel"), FVector2D(650.f, 404.f), FVector2D(100.f, 40.f), [this]() { OnLoginCancelClicked(); }, TEXT("aba"), 14);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Voltar"), FVector2D(20.f, 660.f), FVector2D(110.f, 38.f), [this]() { ShowStage(EAoaLobbyStage::Title); }, TEXT("aba"), 12);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Ver 1.04e"), FVector2D(22.f, 692.f), FVector2D(160.f, 20.f), KLobLabel, 10);
}

void UAoaClientLobbyWidget::BuildCharacterSelect()
{
	AddBackdrop(TEXT("lo_back_01"), FLinearColor(0.72f, 0.75f, 0.84f, 1.f), 0.30f);
	AddLogo(FVector2D(24.f, 14.f), FVector2D(220.f, 110.f), 0.9f);

	// Painel de destaque do personagem selecionado (esquerda)
	AoaClientUi::AddPanel(WidgetTree, RootCanvas, FVector2D(40.f, 128.f), FVector2D(620.f, 468.f), true, 0.90f);
	const bool bSelFilled = SlotFilled.IsValidIndex(SelectedSlot) && SlotFilled[SelectedSlot];
	if (bSelFilled)
	{
		const int32 ClsIdx = FMath::Clamp(ClassIndexFromName(SlotClasses[SelectedSlot]), 0, AoaClientUi::ClassCount() - 1);
		const FLinearColor CCol = AoaClientUi::ClassColor(ClsIdx);
		AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadCI(TEXT("perfil")), FVector2D(84.f, 182.f), FVector2D(136.f, 136.f), CCol * FLinearColor(1.f, 1.f, 1.f, 0.95f));
		AoaClientUi::AddText(WidgetTree, RootCanvas, SlotNames[SelectedSlot], FVector2D(244.f, 180.f), FVector2D(390.f, 40.f), KLobGold, 28, true);
		AoaClientUi::AddText(WidgetTree, RootCanvas, SlotClasses[SelectedSlot], FVector2D(244.f, 226.f), FVector2D(390.f, 28.f), CCol, 18, true);
		AoaClientUi::AddText(WidgetTree, RootCanvas, FString::Printf(TEXT("Level: %d     Resets: 0"), SlotLevels[SelectedSlot]), FVector2D(244.f, 264.f), FVector2D(390.f, 24.f), KLobText, 14, true);
		AoaClientUi::AddText(WidgetTree, RootCanvas, FString::Printf(TEXT("Slot: char_%d   |   Conta: %s"), SelectedSlot + 1, *Account), FVector2D(244.f, 296.f), FVector2D(390.f, 22.f), KLobLabel, 11);
		AoaClientUi::AddText(WidgetTree, RootCanvas, AoaClientUi::ClassDescription(ClsIdx), FVector2D(84.f, 354.f), FVector2D(540.f, 48.f), KLobText, 12, false, ETextJustify::Left, true);
		AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Clique em CONNECT para entrar com este personagem no Mundo Aberto."), FVector2D(84.f, 500.f), FVector2D(540.f, 24.f), KLobLabel, 11);
	}
	else
	{
		AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadCI(TEXT("perfil")), FVector2D(268.f, 174.f), FVector2D(150.f, 150.f), FLinearColor(0.55f, 0.55f, 0.55f, 0.8f));
		AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Empty character"), FVector2D(90.f, 344.f), FVector2D(520.f, 34.f), KLobLabel, 22, true, ETextJustify::Center);
		AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Selecione um espaco vazio e clique em CREATE para criar seu personagem."), FVector2D(90.f, 388.f), FVector2D(520.f, 44.f), KLobLabel, 12, false, ETextJustify::Center, true);
	}

	// Lista de 8 espacos (direita)
	AoaClientUi::AddPanel(WidgetTree, RootCanvas, FVector2D(720.f, 44.f), FVector2D(530.f, 520.f), true, 0.90f);
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector2D RowPos(742.f, 62.f + i * 60.f);
		const bool bSel = (i == SelectedSlot);
		const bool bFilled = SlotFilled.IsValidIndex(i) && SlotFilled[i];
		FString RowLabel;
		if (bFilled)
		{
			RowLabel = FString::Printf(TEXT("%s   ·   %s   ·   Nv %d"), *SlotClasses[i], *SlotNames[i], SlotLevels[i]);
		}
		else
		{
			RowLabel = TEXT("Empty character");
		}
		const FLinearColor RowColor = bSel ? KLobGold : (bFilled ? KLobText : KLobLabel);
		AoaClientUi::AddButton(WidgetTree, RootCanvas, RowLabel, RowPos, FVector2D(486.f, 50.f), [this, i]() { DevSelectSlot(i); }, bSel ? TEXT("row_active") : TEXT("row"), 13, RowColor);
	}

	if (bDeleteConfirm) { BuildDeleteConfirm(); }

	// Rodape estilo cliente original: Create/Menu a esquerda; Connect/Delete a direita
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Create"), FVector2D(40.f, 640.f), FVector2D(120.f, 42.f), [this]() { SelectedClass = FMath::Clamp(SelectedClass, 0, AoaClientUi::ClassCount() - 1); ShowStage(EAoaLobbyStage::CreateCharacter); }, TEXT("aba"), 13, KLobGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Menu"), FVector2D(170.f, 640.f), FVector2D(120.f, 42.f), [this]() { OnBackToTitle(); }, TEXT("aba"), 13);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Connect"), FVector2D(1000.f, 640.f), FVector2D(130.f, 42.f), [this]() { OnConnectClicked(); }, TEXT("aba"), 13, KLobGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Delete"), FVector2D(1140.f, 640.f), FVector2D(120.f, 42.f), [this]() { OnDeleteClicked(); }, TEXT("aba"), 13, KLobText);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(300.f, 648.f), FVector2D(680.f, 30.f), bFeedbackError ? KLobErr : KLobOk, 12, false, ETextJustify::Center, true);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Ver 1.04e"), FVector2D(22.f, 692.f), FVector2D(160.f, 20.f), KLobLabel, 10);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Age of Aether · Cliente original OGOCX Season 6"), FVector2D(880.f, 692.f), FVector2D(380.f, 20.f), KLobLabel, 10, false, ETextJustify::Right);
}

void UAoaClientLobbyWidget::BuildDeleteConfirm()
{
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight), FLinearColor(0.f, 0.f, 0.f, 0.62f));
	AoaClientUi::AddPanel(WidgetTree, RootCanvas, FVector2D(430.f, 236.f), FVector2D(420.f, 220.f), true, 0.96f);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("EXCLUIR PERSONAGEM"), FVector2D(450.f, 252.f), FVector2D(380.f, 30.f), KLobGold, 18, true, ETextJustify::Center);
	const FString Name = SlotFilled.IsValidIndex(SelectedSlot) && SlotFilled[SelectedSlot] ? SlotNames[SelectedSlot] : TEXT("(vazio)");
	AoaClientUi::AddText(WidgetTree, RootCanvas, FString::Printf(TEXT("Deseja realmente excluir '%s' (char_%d)?"), *Name, SelectedSlot + 1), FVector2D(450.f, 300.f), FVector2D(380.f, 44.f), KLobText, 13, false, ETextJustify::Center, true);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("O save local desse personagem sera apagado."), FVector2D(450.f, 348.f), FVector2D(380.f, 22.f), KLobErr, 11, false, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sim, excluir"), FVector2D(500.f, 392.f), FVector2D(130.f, 42.f), [this]() { OnConfirmDeleteYes(); }, TEXT("aba"), 12, KLobErr);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Cancelar"), FVector2D(650.f, 392.f), FVector2D(120.f, 42.f), [this]() { OnConfirmDeleteNo(); }, TEXT("aba"), 12);
}

void UAoaClientLobbyWidget::BuildCreateCharacter()
{
	AddBackdrop(TEXT("lo_back_01"), FLinearColor(0.72f, 0.75f, 0.84f, 1.f), 0.34f);
	AddLogo(FVector2D(24.f, 14.f), FVector2D(200.f, 100.f), 0.86f);

	AoaClientUi::AddPanel(WidgetTree, RootCanvas, FVector2D(280.f, 90.f), FVector2D(720.f, 540.f), true, 0.94f);
	AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadCI(TEXT("divisor")), FVector2D(440.f, 92.f), FVector2D(400.f, 44.f), FLinearColor::White);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("CRIAR PERSONAGEM"), FVector2D(380.f, 112.f), FVector2D(520.f, 34.f), KLobGold, 22, true, ETextJustify::Center);

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Nome do personagem (2-14 letras/numeros):"), FVector2D(330.f, 170.f), FVector2D(620.f, 22.f), KLobLabel, 12);
	CreateNameInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(330.f, 196.f), FVector2D(300.f, 34.f), TEXT("ex.: Admin"));

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Escolha a classe:"), FVector2D(330.f, 248.f), FVector2D(620.f, 22.f), KLobLabel, 12);
	for (int32 i = 0; i < AoaClientUi::ClassCount(); ++i)
	{
		const int32 Col = i % 2;
		const int32 Row = i / 2;
		const FVector2D BP(330.f + Col * 320.f, 276.f + Row * 46.f);
		const bool bSel = (i == SelectedClass);
		AoaClientUi::AddButton(WidgetTree, RootCanvas, AoaClientUi::ClassDisplayName(i), BP, FVector2D(300.f, 41.f), [this, i]() { DevSetCreateClass(i); }, bSel ? TEXT("row_active") : TEXT("row"), 14, bSel ? KLobGold : AoaClientUi::ClassColor(i));
	}
	const int32 ClsIdx = FMath::Clamp(SelectedClass, 0, AoaClientUi::ClassCount() - 1);
	AoaClientUi::AddText(WidgetTree, RootCanvas, AoaClientUi::ClassDescription(ClsIdx), FVector2D(330.f, 462.f), FVector2D(620.f, 28.f), AoaClientUi::ClassColor(ClsIdx), 13, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, RootCanvas, FString::Printf(TEXT("Classe selecionada: %s  ·  espaco livre sera usado automaticamente"), *AoaClientUi::ClassDisplayName(ClsIdx)), FVector2D(330.f, 496.f), FVector2D(620.f, 22.f), KLobLabel, 11, false, ETextJustify::Center);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(330.f, 526.f), FVector2D(620.f, 30.f), bFeedbackError ? KLobErr : KLobOk, 12, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Criar"), FVector2D(620.f, 570.f), FVector2D(130.f, 44.f), [this]() { OnCreateOkClicked(); }, TEXT("aba"), 14, KLobGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Cancelar"), FVector2D(770.f, 570.f), FVector2D(130.f, 44.f), [this]() { OnCreateCancelClicked(); }, TEXT("aba"), 14);
}
