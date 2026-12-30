#include "UI/AoaClientCharacterWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Social/AoaSocialComponent.h"
#include "Foundation/AoaHud.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KChGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KChText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KChLabel(0.70f, 0.68f, 0.62f, 1.f);

	// Janela classica Season 6 (base 190x429 escalada 1.5x) na direita
	constexpr float KChW = 285.f;
	constexpr float KChH = 644.f;
	constexpr float KChX = 1280.f - KChW - 8.f;
	constexpr float KChY = 8.f;

	UTexture2D* LoadLegacyTex(const TCHAR* Name)
	{
		const FString Asset = FString::Printf(TEXT("T_LEG_%s"), Name);
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Asset, *Asset));
	}
	UTexture2D* LoadCITex(const TCHAR* Name)
	{
		const FString Asset = FString::Printf(TEXT("T_CI_%s"), Name);
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientOriginal/%s.%s"), *Asset, *Asset));
	}
}

void UAoaClientCharacterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClientCharacterWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ChScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ChDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ChCanvas"));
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

	const float X = KChX, Y = KChY, W = KChW, H = KChH;

	// Fundo de pedra escura + molduras originais Season 6
	UTexture2D* Stone = LoadCITex(TEXT("fundo_grafite"));
	if (Stone) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Stone, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.44f, 0.44f, 0.46f, 1.f)); }
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.015f, 0.015f, 0.02f, 0.42f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacyTex(TEXT("newui_option_top")), FVector2D(X, Y), FVector2D(W, 82.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacyTex(TEXT("newui_item_back02_L")), FVector2D(X, Y + 76.f), FVector2D(22.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacyTex(TEXT("newui_item_back02_R")), FVector2D(X + W - 22.f, Y + 76.f), FVector2D(22.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacyTex(TEXT("newui_item_back03")), FVector2D(X, Y + H - 62.f), FVector2D(W, 62.f));

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Character"), FVector2D(X + 78.f, Y + 13.f), FVector2D(130.f, 22.f), KChGold, 12, true, ETextJustify::Center);

	// Nome / servidor / nivel
	NameText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Aventureiro"), FVector2D(X + 24.f, Y + 76.f), FVector2D(W - 48.f, 24.f), KChGold, 14, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("MuEMU.pl (Gold) Server"), FVector2D(X + 24.f, Y + 98.f), FVector2D(W - 48.f, 18.f), KChLabel, 9, false, ETextJustify::Center);
	LevelText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Level: 1 | Resets: 0 | Point: 0"), FVector2D(X + 26.f, Y + 118.f), FVector2D(W - 52.f, 20.f), KChGold, 10, true);
	ExpText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Exp: 0 / 100"), FVector2D(X + 26.f, Y + 136.f), FVector2D(W - 52.f, 18.f), KChText, 9);

	// Secao Base Info / atributos (faixas escuras alternadas estilo ref12)
	auto Section = [this](const FString& T, float PX, float PY, float PW)
	{
		AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(PX, PY), FVector2D(PW, 20.f), FLinearColor(0.04f, 0.04f, 0.05f, 0.90f));
		AoaClientUi::AddText(WidgetTree, RootCanvas, T, FVector2D(PX + 6.f, PY + 2.f), FVector2D(PW - 12.f, 18.f), KChGold, 10, true);
	};
	Section(TEXT("Base Info"), X + 22.f, Y + 160.f, W - 44.f);

	const TCHAR* StatLabels[5] = { TEXT("Strength"), TEXT("Agility"), TEXT("Vitality"), TEXT("Energy"), TEXT("Command (DL)") };
	StatValues.Reset();
	for (int32 i = 0; i < 5; ++i)
	{
		const float RY = Y + 184.f + i * 27.f;
		AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + 24.f, RY), FVector2D(W - 48.f, 27.f), FLinearColor(0.035f, 0.035f, 0.04f, 0.80f));
		AoaClientUi::AddText(WidgetTree, RootCanvas, StatLabels[i], FVector2D(X + 32.f, RY + 4.f), FVector2D(110.f, 20.f), KChText, 10, true);
		StatValues.Add(AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + W - 128.f, RY + 4.f), FVector2D(68.f, 20.f), KChGold, 10, true, ETextJustify::Right));
		AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("+"), FVector2D(X + W - 54.f, RY + 1.f),
			FVector2D(25.f, 25.f), [this, i]()
			{
				if (OwnerCharacter && OwnerCharacter->SpendLevelPoint(i)) { RefreshFromModel(); }
			}, TEXT("quad"), 12);
	}

	Section(TEXT("Battle Info"), X + 22.f, Y + 322.f, W - 44.f);
	StatsText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 28.f, Y + 348.f), FVector2D(W - 56.f, 176.f), KChText, 9, false, ETextJustify::Left, true);

	FooterText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 22.f, Y + 530.f), FVector2D(W - 44.f, 34.f), KChLabel, 8, false, ETextJustify::Center, true);

	// Botoes de rodape (icones originais)
	const float By = Y + H - 54.f;
	auto IconBtn = [this](const TCHAR* IconName, const FVector2D& BP, TFunction<void()> Fn)
	{
		UAoaClientButton* B = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), BP, FVector2D(38.f, 38.f), MoveTemp(Fn), TEXT("quad"), 1);
		if (B) { B->SetVisibility(ESlateVisibility::Visible); }
		if (UTexture2D* Icon = LoadCITex(IconName)) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Icon, BP + FVector2D(8.f, 8.f), FVector2D(22.f, 22.f)); }
	};
	IconBtn(TEXT("fechar"), FVector2D(X + 62.f, By), [this]() { OnCloseClicked(); });
	IconBtn(TEXT("bau"), FVector2D(X + 122.f, By), [this]() { OnInventoryClicked(); });
	IconBtn(TEXT("opcoes"), FVector2D(X + 182.f, By), [this]() { OnOptionsClicked(); });

	bBuilt = true;
}

void UAoaClientCharacterWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	RefreshFromModel();
}

void UAoaClientCharacterWidget::RefreshFromModel()
{
	AAoaCharacter* Char = OwnerCharacter;
	if (!Char) { return; }
	const UAoaAttributeComponent* Attr = Char->GetAttributes();
	const UAoaProgressionComponent* Prog = Char->GetProgression();
	const UAoaSocialComponent* Soc = Char->GetSocial();
	const UAoaWalletComponent* Wallet = Char->GetWallet();
	const int32 Level = FMath::Max(1, Char->GetCharacterLevel());
	const FString PName = Soc ? Soc->GetPlayerName() : FString(TEXT("Aventureiro"));
	if (NameText) { NameText->SetText(FText::FromString(PName)); }
	if (LevelText) { LevelText->SetText(FText::FromString(FString::Printf(TEXT("Level %d   |   Pontos livres %d"), Level, Char->GetAvailableLevelPoints()))); }
	if (ExpText) { ExpText->SetText(FText::FromString(FString::Printf(TEXT("Exp: %d / %d    Total XP: %lld"), Prog ? Prog->GetCurrentXP() : 0, Prog ? Prog->GetXPToNext() : 100, Prog ? Prog->GetTotalXP() : 0))); }
	const int32 Atk = Attr ? Attr->GetEffectiveAttack() : 0;
	const int32 Def = Attr ? Attr->GetEffectiveDefense() : 0;
	const int32 MaxHP = Attr ? Attr->GetMaxHP() : 0;
	const int32 MaxMana = Attr ? Attr->GetMaxMana() : 0;
	const auto Primary = Char->GetEffectivePrimaryStats();
	const int32 Vals[5] = { Primary.Strength, Primary.Dexterity, Primary.Vitality, Primary.Energy, Primary.Leadership };
	for (int32 i = 0; i < 5; ++i) { if (StatValues.IsValidIndex(i) && StatValues[i]) { StatValues[i]->SetText(FText::FromString(FString::FromInt(Vals[i]))); } }
	const FVector Loc = Char->GetActorLocation();
	if (StatsText)
	{
		FString EquipLine = TEXT("Equipamentos: nenhum");
		if (const UAoaEquipmentComponent* Eq = Char->GetEquipment())
		{
			TArray<FString> Parts;
			auto AddSlot = [&](EAoaEquipmentSlot EqSlot, const TCHAR* Name) { FAoaEquippedEntry E; if (Eq->GetEquipped(EqSlot, E)) { Parts.Add(FString::Printf(TEXT("%s %s"), Name, *E.DefinitionId.ToString())); } };
			AddSlot(EAoaEquipmentSlot::Weapon, TEXT("Arma:")); AddSlot(EAoaEquipmentSlot::Shield, TEXT("Escudo:"));
			AddSlot(EAoaEquipmentSlot::Helm, TEXT("Elmo:")); AddSlot(EAoaEquipmentSlot::Armor, TEXT("Peitoral:"));
			AddSlot(EAoaEquipmentSlot::Pants, TEXT("Calca:")); AddSlot(EAoaEquipmentSlot::Gloves, TEXT("Luvas:"));
			AddSlot(EAoaEquipmentSlot::Boots, TEXT("Botas:")); AddSlot(EAoaEquipmentSlot::Wings, TEXT("Asas:"));
			if (Parts.Num() > 0) { EquipLine = TEXT("Equipados: ") + FString::Join(Parts, TEXT(", ")); }
		}
		const FString SocLine = Soc ? FString::Printf(TEXT("Grupo: %s   |   Guilda: %s"), Soc->GetPartyMembers().Num() > 0 ? *Soc->FormatParty() : TEXT("nenhum"), Soc->GetGuildName().IsEmpty() ? TEXT("nenhuma") : *Soc->GetGuildName()) : FString();
		StatsText->SetText(FText::FromString(FString::Printf(
			TEXT("HP: %d / %d          Mana: %d / %d\nAtaque: %d          Defesa: %d\nZen: %lld\nLocal: %s\n%s\n%s"),
			Attr ? Attr->GetCurrentHP() : 0, MaxHP, Attr ? Attr->GetCurrentMana() : 0, MaxMana,
			Atk, Def, Wallet ? Wallet->GetBalance() : int64(0), *FAoaHudModel::FormatLocation(Loc), *EquipLine, *SocLine)));
	}
	if (FooterText) { FooterText->SetText(FText::FromString(TEXT("Strength aumenta o ataque, Agility a defesa,\nVitality o HP maximo e Energy a mana."))); }
	SummaryString = FString::Printf(TEXT("name=%s level=%d hp=%d/%d mp=%d/%d atk=%d def=%d gold=%lld"),
		*PName, Level, Attr ? Attr->GetCurrentHP() : 0, MaxHP, Attr ? Attr->GetCurrentMana() : 0, MaxMana, Atk, Def, Wallet ? Wallet->GetBalance() : int64(0));
}

void UAoaClientCharacterWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.25f) { TickAccum = 0.f; RefreshFromModel(); }
}

FReply UAoaClientCharacterWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::C || Key == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClientCharacterWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
void UAoaClientCharacterWidget::OnInventoryClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleInventory(); }
}
void UAoaClientCharacterWidget::OnFriendsClicked() { if (OwnerCharacter) { OwnerCharacter->ToggleClientFriendsPanel(); } OnCloseRequested.Broadcast(); }
void UAoaClientCharacterWidget::OnOptionsClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->OpenClientOptionsPanel(); }
}
