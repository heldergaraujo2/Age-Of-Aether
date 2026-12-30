#include "UI/AoaClassicConfigEditorWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "UI/AoaClassicMinimapWidget.h"
#include "Character/AoaCharacter.h"
#include "Network/AoaConnectServerSubsystem.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaJoinServerSubsystem.h"
#include "Network/AoaDataServerSubsystem.h"
#include "World/AoaCashShopSubsystem.h"
#include "World/AoaExpandedInventorySubsystem.h"
#include "World/AoaWarehouseSubsystem.h"
#include "World/AoaMasterSkillSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

static FString AoaCfgJsonValueText(const TSharedPtr<FJsonValue>& V);
static FString AoaCfgObjectText(const TSharedPtr<FJsonObject>& Obj);

namespace
{
	const FLinearColor KCfGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KCfText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KCfLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KCfErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KCfOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KCfX = 150.f, KCfY = 30.f, KCfW = 980.f, KCfH = 660.f;
	const float KCfRowH = 40.f;
}

void UAoaClassicConfigEditorWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicConfigEditorWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("CfScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CfDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CfCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KCfX, KCfY), FVector2D(KCfW, KCfH), TEXT("Configuracoes / Editor  (F7)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Escalares"), FVector2D(KCfX + KCfW - 184.f, KCfY + 7.f), FVector2D(70.f, 28.f), [this]() { OnScalarModeClicked(); }, TEXT("aba"), 8, KCfText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Arrays"), FVector2D(KCfX + KCfW - 108.f, KCfY + 7.f), FVector2D(62.f, 28.f), [this]() { OnArrayModeClicked(); }, TEXT("aba"), 8, KCfGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KCfX + KCfW - 40.f, KCfY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KCfGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CfDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	StatusText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KCfX + 26.f, KCfY + 60.f), FVector2D(KCfW - 52.f, 18.f), KCfText, 10, true, ETextJustify::Left);
	const float GridBottom = KCfY + 108.f + KCfRowH * PerPage;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KCfX + 330.f, GridBottom + 8.f), FVector2D(40.f, 28.f), [this]() { OnPrevPageClicked(); }, TEXT("aba"), 10);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KCfX + 374.f, GridBottom + 13.f), FVector2D(120.f, 18.f), KCfGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KCfX + 498.f, GridBottom + 8.f), FVector2D(40.f, 28.f), [this]() { OnNextPageClicked(); }, TEXT("aba"), 10);

	const float BY = GridBottom + 46.f;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Salvar & Aplicar"), FVector2D(KCfX + 26.f, BY), FVector2D(170.f, 34.f), [this]() { OnSaveApplyClicked(); }, TEXT("aba"), 10, KCfGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Salvar runtime.json"), FVector2D(KCfX + 204.f, BY), FVector2D(160.f, 34.f), [this]() { OnSaveClicked(); }, TEXT("aba"), 9, KCfText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Aplicar (recarregar)"), FVector2D(KCfX + 372.f, BY), FVector2D(160.f, 34.f), [this]() { OnApplyClicked(); }, TEXT("aba"), 9, KCfText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Recarregar arquivo"), FVector2D(KCfX + 540.f, BY), FVector2D(150.f, 34.f), [this]() { OnReloadClicked(); }, TEXT("aba"), 9, KCfText);
	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KCfX + 26.f, BY + 42.f), FVector2D(KCfW - 52.f, 32.f), KCfLabel, 9, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KCfX + 26.f, BY + 76.f), FVector2D(KCfW - 52.f, 20.f), KCfOk, 10, false, ETextJustify::Left, true);
	bBuilt = true;
}

int32 UAoaClassicConfigEditorWidget::LoadFromDisk()
{
	Entries.Reset();
	RootObject.Reset();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *ConfigPath)) { return 0; }
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid()) { RootObject.Reset(); return 0; }
	static const TCHAR* SectionOrder[] = {
		TEXT("connect_server"), TEXT("game_server"), TEXT("protocol_c3c4"), TEXT("join_server"), TEXT("data_server"),
		TEXT("events"), TEXT("chaos_mix"), TEXT("quests"), TEXT("cash_shop"), TEXT("expanded_inventory"),
		TEXT("warehouse"), TEXT("master_tree"), TEXT("minimap")
	};
	TArray<FString> Sections;
	for (const TCHAR* S : SectionOrder) { if (RootObject->HasField(S)) { Sections.Add(S); } }
	for (const auto& Pair : RootObject->Values)
	{
		const FString TopKey = FString(Pair.Key);
		if (TopKey.StartsWith(TEXT("_")) || Sections.Contains(TopKey)) { continue; }
		if (Pair.Value.IsValid() && Pair.Value->Type == EJson::Object) { if (TopKey == TEXT("protocol_c3c4") || TopKey == TEXT("master_tree") || TopKey == TEXT("minimap")) { Sections.Add(TopKey); } }
	}
	for (const FString& SectionName : Sections)
	{
		const TSharedPtr<FJsonValue> SV = RootObject->TryGetField(SectionName);
		if (!SV.IsValid() || SV->Type != EJson::Object) { continue; }
		const TSharedPtr<FJsonObject> SO = SV->AsObject();
		TArray<FString> Keys;
		for (const auto& Pair : SO->Values)
		{
			const FString KeyStr = FString(Pair.Key);
			if (KeyStr.StartsWith(TEXT("_"))) { continue; }
			if (!Pair.Value.IsValid()) { continue; }
			if (Pair.Value->Type == EJson::Object || Pair.Value->Type == EJson::Array) { continue; }
			Keys.Add(KeyStr);
		}
		Keys.Sort();
		for (const FString& Key : Keys)
		{
			const TSharedPtr<FJsonValue> V = SO->TryGetField(Key);
			FEntry E;
			E.Section = SectionName;
			E.Key = Key;
			if (V->Type == EJson::Boolean) { E.Type = TEXT("bool"); E.bBool = V->AsBool(); }
			else if (V->Type == EJson::Number)
			{
				E.Num = V->AsNumber();
				E.Type = FMath::IsNearlyEqual(E.Num, FMath::RoundToDouble(E.Num), 1e-9) ? TEXT("int") : TEXT("float");
			}
			else { E.Type = TEXT("string"); E.Str = V->AsString(); }
			Entries.Add(MoveTemp(E));
		}
	}
	LoadArraysFromRoot();
	return Entries.Num();
}

void UAoaClassicConfigEditorWidget::LoadArraysFromRoot()
{
	Arrays.Reset();
	if (!RootObject.IsValid()) { return; }
	static const TCHAR* SectionOrder[] = {
		TEXT("connect_server"), TEXT("game_server"), TEXT("protocol_c3c4"), TEXT("join_server"), TEXT("data_server"),
		TEXT("events"), TEXT("chaos_mix"), TEXT("quests"), TEXT("cash_shop"), TEXT("expanded_inventory"),
		TEXT("warehouse"), TEXT("master_tree"), TEXT("minimap")
	};
	for (const TCHAR* S : SectionOrder)
	{
		const TSharedPtr<FJsonValue> SV = RootObject->TryGetField(S);
		if (!SV.IsValid() || SV->Type != EJson::Object) { continue; }
		const TSharedPtr<FJsonObject> SO = SV->AsObject();
		if (!SO.IsValid()) { continue; }
		TArray<FString> Keys;
		for (const auto& Pair : SO->Values)
		{
			const FString KeyStr = FString(Pair.Key);
			if (KeyStr.StartsWith(TEXT("_")) || !Pair.Value.IsValid()) { continue; }
			if (Pair.Value->Type != EJson::Array) { continue; }
			Keys.Add(KeyStr);
		}
		Keys.Sort();
		for (const FString& Key : Keys)
		{
			const TSharedPtr<FJsonValue> V = SO->TryGetField(Key);
			if (!V.IsValid()) { continue; }
			const TArray<TSharedPtr<FJsonValue>>& Arr = V->AsArray();
			FArrayEntry A;
			A.Section = S;
			A.Key = Key;
			A.Count = Arr.Num();
			A.ElemType = TEXT("string");
			if (Arr.Num() > 0 && Arr[0].IsValid())
			{
				const EJson T0 = Arr[0]->Type;
				if (T0 == EJson::Array) { continue; }
				if (T0 == EJson::Object) { A.ElemType = TEXT("object"); } // UE-CP-105: array de objetos (campos editaveis)
				else if (T0 == EJson::Boolean) { A.ElemType = TEXT("bool"); }
				else if (T0 == EJson::Number)
				{
					const double N = Arr[0]->AsNumber();
					A.ElemType = FMath::IsNearlyEqual(N, FMath::RoundToDouble(N), 1e-9) ? TEXT("int") : TEXT("float");
				}
			}
			Arrays.Add(MoveTemp(A));
		}
	}
	bArrayMode = false;
}

bool UAoaClassicConfigEditorWidget::WriteToDisk()
{
	if (!RootObject.IsValid() || ConfigPath.IsEmpty()) { return false; }
	for (const FEntry& E : Entries)
	{
		const TSharedPtr<FJsonValue> SV = RootObject->TryGetField(E.Section);
		if (!SV.IsValid() || SV->Type != EJson::Object) { continue; }
		const TSharedPtr<FJsonObject> SO = SV->AsObject();
		if (E.Type == TEXT("bool")) { SO->SetBoolField(E.Key, E.bBool); }
		else if (E.Type == TEXT("int")) { SO->SetNumberField(E.Key, FMath::RoundToDouble(E.Num)); }
		else if (E.Type == TEXT("float")) { SO->SetNumberField(E.Key, E.Num); }
		else { SO->SetStringField(E.Key, E.Str); }
	}
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(RootObject.ToSharedRef(), Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ConfigPath), true);
	if (!FFileHelper::SaveStringToFile(Out, *ConfigPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { return false; }
	for (FEntry& E : Entries) { E.bDirty = false; }
	for (FArrayEntry& A : Arrays) { A.bDirty = false; }
	return true;
}

FString UAoaClassicConfigEditorWidget::EntryValueText(const FEntry& E)
{
	if (E.Type == TEXT("bool")) { return E.bBool ? TEXT("true") : TEXT("false"); }
	if (E.Type == TEXT("float")) { return FString::Printf(TEXT("%.4g"), E.Num); }
	if (E.Type == TEXT("string")) { return FString::Printf(TEXT("\"%s\""), *E.Str.Left(40)); }
	return FString::Printf(TEXT("%lld"), static_cast<int64>(FMath::RoundToDouble(E.Num)));
}

FString UAoaClassicConfigEditorWidget::EntryTypeLabel(const FEntry& E)
{
	return E.Type + (E.bDirty ? TEXT("*") : TEXT(""));
}

void UAoaClassicConfigEditorWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (ConfigPath.IsEmpty())
	{
		ConfigPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json")));
	}
	if (!bBuilt) { BuildTree(); }
	Page = 0; Selected = 0; Feedback.Empty(); bFeedbackError = false;
	LoadFromDisk();
	RefreshFromModel();
}

void UAoaClassicConfigEditorWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(190)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCfErr : KCfOk));
	}
}

void UAoaClassicConfigEditorWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	if (bArrayMode) { RebuildArrayDynamic(); return; }
	DynamicCanvas->ClearChildren();
	const int32 Total = Entries.Num();
	const int32 Pages = FMath::Max(1, (Total + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	const int32 Dirty = [this]() { int32 N = 0; for (const FEntry& E : Entries) { if (E.bDirty) { ++N; } } return N; }();
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("Arquivo: %s   |   %d configuracoes escalares   |   %d alteradas nao salvas"), *ConfigPath, Total, Dirty)));
	}
	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (Idx >= Total) { break; }
		const FEntry& E = Entries[Idx];
		const float Y = KCfY + 108.f + i * KCfRowH;
		const bool bSel = (Idx == Selected);
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KCfX + 24.f, Y), FVector2D(KCfW - 48.f, KCfRowH - 3.f), bSel ? FLinearColor(0.20f, 0.16f, 0.07f, 0.95f) : FLinearColor(0.05f, 0.05f, 0.065f, 0.92f));
		const FLinearColor ValColor = E.bDirty ? KCfGold : KCfText;
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s.%s"), *E.Section, *E.Key), FVector2D(KCfX + 32.f, Y + 8.f), FVector2D(300.f, 18.f), KCfText, 9, true, ETextJustify::Left);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s  [%s]"), *EntryValueText(E), *EntryTypeLabel(E)), FVector2D(KCfX + 340.f, Y + 8.f), FVector2D(220.f, 18.f), ValColor, 9, true, ETextJustify::Left);
		if (E.Type != TEXT("string"))
		{
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("-"), FVector2D(KCfX + KCfW - 176.f, Y + 5.f), FVector2D(38.f, 28.f), [this, Idx]() { DevAdjust(Idx, -1); }, TEXT("aba"), 10);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, E.Type == TEXT("bool") ? TEXT("Alternar") : TEXT("+"), FVector2D(KCfX + KCfW - 134.f, Y + 5.f), FVector2D(E.Type == TEXT("bool") ? 92.f : 38.f, 28.f), [this, Idx]() { DevAdjust(Idx, 1); }, TEXT("aba"), 8, KCfGold);
		}
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), FVector2D(KCfX + 26.f, Y), FVector2D(560.f, KCfRowH - 3.f), [this, Idx]() { Selected = Idx; RefreshFromModel(); }, TEXT("row"), 1);
	}
	if (InfoText)
	{
		InfoText->SetText(FText::FromString(TEXT("Edite com [-] [+] ou use os comandos cfg set <secao> <chave> <valor>. 'Salvar & Aplicar' grava o runtime.json e recarrega ConnectServer/GameServer/JoinServer/DataServer/CashShop/Inventario Expandido/Armazem/Arvore Master/Minimapa/eventos.")));
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(190)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCfErr : KCfOk));
	}
	SummaryString = FString::Printf(TEXT("entries=%d dirty=%d page=%d/%d selected=%d feedback=%s arrays=%d arrayMode=0 arrayDirty=%d"),
		Total, Dirty, Page + 1, Pages, Selected, *Feedback.Left(100), Arrays.Num(), [this]() { int32 N = 0; for (const FArrayEntry& A : Arrays) { if (A.bDirty) { ++N; } } return N; }());
}

void UAoaClassicConfigEditorWidget::RebuildArrayDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	struct FRow { int32 Arr; int32 Elem; bool bHeader; bool bObjHeader; bool bField; FString Field; };
	TArray<FRow> Rows;
	int32 TotalElems = 0, ArrayDirty = 0, ObjectArrays = 0, ObjectFields = 0;
	for (int32 a = 0; a < Arrays.Num(); ++a)
	{
		SyncArrayMeta(Arrays[a]);
		TotalElems += Arrays[a].Count;
		if (Arrays[a].bDirty) { ++ArrayDirty; }
		Rows.Add({ a, -1, true, false, false, FString() });
		TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Arrays[a].Section, Arrays[a].Key);
		if (Arrays[a].ElemType == TEXT("object"))
		{
			++ObjectArrays;
			if (Arr)
			{
				for (int32 e = 0; e < Arr->Num(); ++e)
				{
					Rows.Add({ a, e, false, true, false, FString() });
					if ((*Arr)[e].IsValid() && (*Arr)[e]->Type == EJson::Object && (*Arr)[e]->AsObject().IsValid())
					{
						TArray<FString> Fields;
						for (const auto& Pair : (*Arr)[e]->AsObject()->Values) { Fields.Add(FString(Pair.Key)); }
						Fields.Sort();
						for (const FString& F : Fields) { Rows.Add({ a, e, false, false, true, F }); ++ObjectFields; }
					}
				}
			}
		}
		else if (Arr)
		{
			for (int32 e = 0; e < Arr->Num(); ++e) { Rows.Add({ a, e, false, false, false, FString() }); }
		}
	}
	const int32 Total = Rows.Num();
	const int32 Pages = FMath::Max(1, (Total + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("Arquivo: %s   |   MODO ARRAYS: %d listas (%d de objetos, %d campos), %d elementos   |   %d listas alteradas nao salvas"), *ConfigPath, Arrays.Num(), ObjectArrays, ObjectFields, TotalElems, ArrayDirty)));
	}
	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (Idx >= Total) { break; }
		const FRow& Row = Rows[Idx];
		const FArrayEntry& A = Arrays[Row.Arr];
		const float Y = KCfY + 108.f + i * KCfRowH;
		if (Row.bHeader)
		{
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KCfX + 24.f, Y), FVector2D(KCfW - 48.f, KCfRowH - 3.f), FLinearColor(0.14f, 0.11f, 0.05f, 0.95f));
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s.%s"), *A.Section, *A.Key), FVector2D(KCfX + 32.f, Y + 8.f), FVector2D(260.f, 18.f), KCfGold, 9, true, ETextJustify::Left);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("[array<%s> %d itens]%s"), *A.ElemType, A.Count, A.bDirty ? TEXT(" *") : TEXT("")), FVector2D(KCfX + 300.f, Y + 8.f), FVector2D(240.f, 18.f), A.bDirty ? KCfGold : KCfText, 9, true, ETextJustify::Left);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("+ item"), FVector2D(KCfX + KCfW - 250.f, Y + 5.f), FVector2D(100.f, 28.f), [this, S = A.Section, K = A.Key]() { DevAddArrayElement(S, K, TEXT("")); }, TEXT("aba"), 8, KCfGold);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("- ultimo"), FVector2D(KCfX + KCfW - 144.f, Y + 5.f), FVector2D(100.f, 28.f), [this, S = A.Section, K = A.Key, N = A.Count]() { if (N > 0) { DevRemoveArrayElement(S, K, N - 1); } }, TEXT("aba"), 8, KCfText);
		}
		else if (Row.bObjHeader)
		{
			// UE-CP-105: elemento de array de objetos (ex.: game_server.pk_safe_zones[0]) + campos nas linhas seguintes
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KCfX + 24.f, Y), FVector2D(KCfW - 48.f, KCfRowH - 3.f), FLinearColor(0.085f, 0.075f, 0.055f, 0.94f));
			const FString ValText = GetObjectFieldsText(A.Section, A.Key, Row.Elem);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s.%s[%d]"), *A.Section, *A.Key, Row.Elem), FVector2D(KCfX + 32.f, Y + 8.f), FVector2D(230.f, 18.f), KCfGold, 9, true, ETextJustify::Left);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, ValText.Left(92), FVector2D(KCfX + 262.f, Y + 8.f), FVector2D(680.f, 18.f), A.bDirty ? KCfGold : KCfText, 8, true, ETextJustify::Left);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("X"), FVector2D(KCfX + KCfW - 80.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem]() { DevRemoveArrayElement(S, K, E); }, TEXT("aba"), 8, KCfErr);
		}
		else if (Row.bField)
		{
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KCfX + 24.f, Y), FVector2D(KCfW - 48.f, KCfRowH - 3.f), FLinearColor(0.045f, 0.05f, 0.06f, 0.92f));
			TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(A.Section, A.Key);
			TSharedPtr<FJsonValue> V;
			if (Arr && Arr->IsValidIndex(Row.Elem) && (*Arr)[Row.Elem].IsValid() && (*Arr)[Row.Elem]->Type == EJson::Object && (*Arr)[Row.Elem]->AsObject().IsValid())
			{
				V = (*Arr)[Row.Elem]->AsObject()->TryGetField(Row.Field);
			}
			const FString ValText = AoaCfgJsonValueText(V);
			FString TypeLbl = TEXT("string");
			if (V.IsValid() && V->Type == EJson::Boolean) { TypeLbl = TEXT("bool"); }
			else if (V.IsValid() && V->Type == EJson::Number)
			{
				const double N = V->AsNumber();
				TypeLbl = FMath::IsNearlyEqual(N, FMath::RoundToDouble(N), 1e-9) ? TEXT("int") : TEXT("float");
			}
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("    %s.%s[%d].%s"), *A.Section, *A.Key, Row.Elem, *Row.Field), FVector2D(KCfX + 40.f, Y + 8.f), FVector2D(360.f, 18.f), KCfLabel, 9, false, ETextJustify::Left);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("= %s [%s]"), *ValText.Left(48), *TypeLbl), FVector2D(KCfX + 410.f, Y + 8.f), FVector2D(360.f, 18.f), A.bDirty ? KCfGold : KCfText, 9, true, ETextJustify::Left);
			if (V.IsValid() && V->Type == EJson::Boolean)
			{
				const bool bCur = V->AsBool();
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Alternar"), FVector2D(KCfX + KCfW - 250.f, Y + 5.f), FVector2D(92.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem, F = Row.Field, bCur]() { DevSetObjectField(S, K, E, F, bCur ? TEXT("false") : TEXT("true")); }, TEXT("aba"), 8, KCfGold);
			}
			else if (V.IsValid() && V->Type == EJson::Number)
			{
				const double CurN = V->AsNumber();
				const bool bIsInt = FMath::IsNearlyEqual(CurN, FMath::RoundToDouble(CurN), 1e-9);
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("-"), FVector2D(KCfX + KCfW - 250.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem, F = Row.Field, CurN, bIsInt]()
				{
					const double Nv = FMath::Max(0.0, bIsInt ? FMath::RoundToDouble(CurN) - 1.0 : CurN - 0.1);
					DevSetObjectField(S, K, E, F, bIsInt ? FString::Printf(TEXT("%lld"), static_cast<int64>(Nv)) : FString::Printf(TEXT("%.4g"), Nv));
				}, TEXT("aba"), 10);
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("+"), FVector2D(KCfX + KCfW - 208.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem, F = Row.Field, CurN, bIsInt]()
				{
					const double Nv = bIsInt ? FMath::RoundToDouble(CurN) + 1.0 : CurN + 0.1;
					DevSetObjectField(S, K, E, F, bIsInt ? FString::Printf(TEXT("%lld"), static_cast<int64>(Nv)) : FString::Printf(TEXT("%.4g"), Nv));
				}, TEXT("aba"), 8, KCfGold);
			}
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Zerar"), FVector2D(KCfX + KCfW - 144.f, Y + 5.f), FVector2D(56.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem, F = Row.Field]() { DevSetObjectField(S, K, E, F, TEXT("")); }, TEXT("aba"), 8, KCfText);
		}
		else
		{
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KCfX + 24.f, Y), FVector2D(KCfW - 48.f, KCfRowH - 3.f), FLinearColor(0.05f, 0.05f, 0.065f, 0.92f));
			const FString ValText = GetArrayElementText(A.Section, A.Key, Row.Elem);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s.%s[%d]"), *A.Section, *A.Key, Row.Elem), FVector2D(KCfX + 32.f, Y + 8.f), FVector2D(300.f, 18.f), KCfText, 9, true, ETextJustify::Left);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, ValText.Left(44), FVector2D(KCfX + 340.f, Y + 8.f), FVector2D(300.f, 18.f), A.bDirty ? KCfGold : KCfText, 9, true, ETextJustify::Left);
			if (A.ElemType == TEXT("int") || A.ElemType == TEXT("float"))
			{
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("-"), FVector2D(KCfX + KCfW - 250.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem]() { DevArrayAdjust(S, K, E, -1); }, TEXT("aba"), 10);
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("+"), FVector2D(KCfX + KCfW - 208.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem]() { DevArrayAdjust(S, K, E, 1); }, TEXT("aba"), 8, KCfGold);
			}
			else if (A.ElemType == TEXT("bool"))
			{
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Alternar"), FVector2D(KCfX + KCfW - 250.f, Y + 5.f), FVector2D(92.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem]() { DevArrayAdjust(S, K, E, 1); }, TEXT("aba"), 8, KCfGold);
			}
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("X"), FVector2D(KCfX + KCfW - 80.f, Y + 5.f), FVector2D(38.f, 28.f), [this, S = A.Section, K = A.Key, E = Row.Elem]() { DevRemoveArrayElement(S, K, E); }, TEXT("aba"), 8, KCfErr);
		}
	}
	if (Arrays.Num() == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nenhuma lista (array) editavel encontrada no runtime.json."), FVector2D(KCfX + 32.f, KCfY + 120.f), FVector2D(600.f, 20.f), KCfLabel, 10, false, ETextJustify::Left);
	}
	if (InfoText)
	{
		InfoText->SetText(FText::FromString(TEXT("MODO ARRAYS: escalares [+ item]/[- ultimo]/[-]/[+]/[Alternar]/[X]; objetos = cada campo e uma linha editavel [-]/[+]/[Alternar] (texto: cfg objectset <secao> <chave> <idx> <campo> <valor>; cfg objectget/objectfields/objectadd). 'Salvar & Aplicar' grava runtime.json e recarrega os subsistemas.")));
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(190)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCfErr : KCfOk));
	}
	SummaryString = FString::Printf(TEXT("entries=%d dirty=%d page=%d/%d selected=%d feedback=%s arrays=%d objectArrays=%d objectFields=%d arrayMode=1 arrayDirty=%d"),
		Entries.Num(), 0, Page + 1, Pages, Selected, *Feedback.Left(100), Arrays.Num(), ObjectArrays, ObjectFields, ArrayDirty);
}

void UAoaClassicConfigEditorWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildDynamic();
}

void UAoaClassicConfigEditorWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 1.0f) { TickAccum = 0.f; }
}

FReply UAoaClassicConfigEditorWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::F7 || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 UAoaClassicConfigEditorWidget::FindEntry(const FString& Section, const FString& Key) const
{
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		if (Entries[i].Section.Equals(Section, ESearchCase::IgnoreCase) && Entries[i].Key.Equals(Key, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

FString UAoaClassicConfigEditorWidget::GetEntryText(int32 Index) const
{
	if (!Entries.IsValidIndex(Index)) { return TEXT("invalid"); }
	const FEntry& E = Entries[Index];
	return FString::Printf(TEXT("%s.%s = %s [%s]%s"), *E.Section, *E.Key, *EntryValueText(E), *E.Type, E.bDirty ? TEXT(" *dirty") : TEXT(""));
}

FString UAoaClassicConfigEditorWidget::DevAdjust(int32 Index, int32 Delta)
{
	if (!Entries.IsValidIndex(Index)) { return TEXT("adjust=invalid"); }
	FEntry& E = Entries[Index];
	if (E.Type == TEXT("bool")) { E.bBool = !E.bBool; }
	else if (E.Type == TEXT("int")) { E.Num = FMath::Max(0.0, E.Num + Delta); }
	else if (E.Type == TEXT("float")) { E.Num = FMath::Max(0.0, E.Num + Delta * 0.1); }
	else { return FString::Printf(TEXT("adjust=0 reason=tipo_string (use cfg set)")); }
	E.bDirty = true;
	Selected = Index;
	SetFeedback(FString::Printf(TEXT("Alterado (nao salvo): %s"), *GetEntryText(Index)), false);
	RefreshFromModel();
	return FString::Printf(TEXT("adjust=ok %s"), *GetEntryText(Index));
}

FString UAoaClassicConfigEditorWidget::DevSetValue(const FString& Section, const FString& Key, const FString& Value)
{
	const int32 Idx = FindEntry(Section, Key);
	if (Idx == INDEX_NONE) { return FString::Printf(TEXT("set=0 reason=chave_inexistente (%s.%s)"), *Section, *Key); }
	FEntry& E = Entries[Idx];
	if (E.Type == TEXT("bool"))
	{
		const FString L = Value.ToLower();
		E.bBool = (L == TEXT("1") || L == TEXT("true") || L == TEXT("sim") || L == TEXT("on"));
	}
	else if (E.Type == TEXT("int") || E.Type == TEXT("float"))
	{
		E.Num = FCString::Atod(*Value);
	}
	else { E.Str = Value; }
	E.bDirty = true;
	Selected = Idx;
	Page = Idx / PerPage;
	SetFeedback(FString::Printf(TEXT("Valor definido: %s"), *GetEntryText(Idx)), false);
	RefreshFromModel();
	return FString::Printf(TEXT("set=ok %s"), *GetEntryText(Idx));
}

FString UAoaClassicConfigEditorWidget::DevFindText(const FString& Section, const FString& Key)
{
	const int32 Idx = FindEntry(Section, Key);
	return Idx == INDEX_NONE ? FString(TEXT("not found")) : GetEntryText(Idx);
}

FString UAoaClassicConfigEditorWidget::DevSave()
{
	const bool bOk = WriteToDisk();
	SetFeedback(bOk ? FString::Printf(TEXT("runtime.json salvo (%s)"), *ConfigPath) : FString(TEXT("Falha ao salvar runtime.json")), !bOk);
	RefreshFromModel();
	return bOk ? TEXT("save=ok") : TEXT("save=0");
}

FString UAoaClassicConfigEditorWidget::DevApply()
{
	UWorld* W = GetWorld();
	if (!W) { return TEXT("apply=0 reason=sem_world"); }
	FString Done;
	if (UAoaConnectServerSubsystem* CS = W->GetSubsystem<UAoaConnectServerSubsystem>()) { CS->ReloadConfig(); Done += TEXT("connect "); }
	if (UAoaGameServerSubsystem* GS = W->GetSubsystem<UAoaGameServerSubsystem>()) { GS->ReloadConfig(); Done += TEXT("game "); }
	if (UAoaJoinServerSubsystem* JS = W->GetSubsystem<UAoaJoinServerSubsystem>()) { JS->ReloadConfig(); Done += TEXT("join "); }
	if (UAoaDataServerSubsystem* DS = W->GetSubsystem<UAoaDataServerSubsystem>()) { DS->ReloadConfig(); Done += TEXT("data "); }
	if (UAoaCashShopSubsystem* Cash = W->GetSubsystem<UAoaCashShopSubsystem>()) { Cash->ReloadConfig(); Done += TEXT("cashshop "); }
	if (UAoaExpandedInventorySubsystem* Ex = W->GetSubsystem<UAoaExpandedInventorySubsystem>()) { Ex->ReloadConfig(); Ex->LoadStore(); if (OwnerCharacter) { Ex->ApplyToCharacter(OwnerCharacter); } Done += TEXT("expinv "); }
	if (UAoaWarehouseSubsystem* Wh = W->GetSubsystem<UAoaWarehouseSubsystem>()) { Wh->ReloadConfig(); Done += TEXT("warehouse "); }
	if (UAoaMasterSkillSubsystem* Mt = W->GetSubsystem<UAoaMasterSkillSubsystem>()) { Mt->ReloadConfig(); if (OwnerCharacter) { Mt->ApplyAttributeEffects(OwnerCharacter); } Done += TEXT("master "); }
	if (OwnerCharacter)
	{
		if (UAoaClassicMinimapWidget* Mm = OwnerCharacter->GetClassicMinimapWidget()) { Mm->ReloadConfig(); Mm->RefreshNow(); Done += TEXT("minimap "); }
		OwnerCharacter->DevGameDataCommand(TEXT("applyruntime"));
		OwnerCharacter->DevGameDataCommand(TEXT("eventsreload"));
		OwnerCharacter->DevGameDataCommand(TEXT("quest reload"));
		OwnerCharacter->DevGameDataCommand(TEXT("chaos reload"));
		Done += TEXT("runtime ");
	}
	SetFeedback(FString::Printf(TEXT("Configuracoes aplicadas: %s"), *Done), false);
	RefreshFromModel();
	return FString::Printf(TEXT("apply=ok %s"), *Done);
}

FString UAoaClassicConfigEditorWidget::DevSaveAndApply()
{
	const FString S = DevSave();
	if (!S.Contains(TEXT("ok"))) { return S; }
	const FString A = DevApply();
	return S + TEXT(" | ") + A;
}

FString UAoaClassicConfigEditorWidget::DevReload()
{
	const int32 N = LoadFromDisk();
	SetFeedback(FString::Printf(TEXT("runtime.json recarregado (%d configuracoes)"), N), N <= 0);
	RefreshFromModel();
	return FString::Printf(TEXT("reload=%d entries=%d"), N, Entries.Num());
}

void UAoaClassicConfigEditorWidget::DevSetPage(int32 NewPage) { Page = FMath::Max(0, NewPage); RefreshFromModel(); }
void UAoaClassicConfigEditorWidget::OnSaveClicked() { DevSave(); }
void UAoaClassicConfigEditorWidget::OnApplyClicked() { DevApply(); }
void UAoaClassicConfigEditorWidget::OnSaveApplyClicked() { DevSaveAndApply(); }
void UAoaClassicConfigEditorWidget::OnReloadClicked() { DevReload(); }
void UAoaClassicConfigEditorWidget::OnPrevPageClicked() { Page = FMath::Max(0, Page - 1); RefreshFromModel(); }
void UAoaClassicConfigEditorWidget::OnNextPageClicked() { ++Page; RefreshFromModel(); }
void UAoaClassicConfigEditorWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
void UAoaClassicConfigEditorWidget::OnScalarModeClicked() { DevSetArrayMode(false); }
void UAoaClassicConfigEditorWidget::OnArrayModeClicked() { DevSetArrayMode(true); }

// ---------------------------------------------------------------- Arrays (listas) editaveis

TSharedPtr<FJsonObject> UAoaClassicConfigEditorWidget::GetSectionObject(const FString& Section) const
{
	if (!RootObject.IsValid()) { return nullptr; }
	const TSharedPtr<FJsonValue> SV = RootObject->TryGetField(Section);
	if (!SV.IsValid() || SV->Type != EJson::Object) { return nullptr; }
	return SV->AsObject();
}

TArray<TSharedPtr<FJsonValue>>* UAoaClassicConfigEditorWidget::GetArrayField(const FString& Section, const FString& Key) const
{
	const TSharedPtr<FJsonObject> SO = GetSectionObject(Section);
	if (!SO.IsValid()) { return nullptr; }
	const TSharedPtr<FJsonValue> V = SO->TryGetField(Key);
	if (!V.IsValid() || V->Type != EJson::Array) { return nullptr; }
	return const_cast<TArray<TSharedPtr<FJsonValue>>*>(&V->AsArray());
}

int32 UAoaClassicConfigEditorWidget::FindArray(const FString& Section, const FString& Key) const
{
	for (int32 i = 0; i < Arrays.Num(); ++i)
	{
		if (Arrays[i].Section.Equals(Section, ESearchCase::IgnoreCase) && Arrays[i].Key.Equals(Key, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

bool UAoaClassicConfigEditorWidget::SyncArrayMeta(FArrayEntry& A)
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(A.Section, A.Key);
	if (!Arr) { A.Count = 0; return false; }
	A.Count = Arr->Num();
	return true;
}

static FString AoaCfgJsonValueText(const TSharedPtr<FJsonValue>& V);

static FString AoaCfgObjectText(const TSharedPtr<FJsonObject>& Obj)
{
	if (!Obj.IsValid()) { return TEXT("{}"); }
	TArray<FString> Keys;
	for (const auto& Pair : Obj->Values) { Keys.Add(FString(Pair.Key)); }
	Keys.Sort();
	FString Out = TEXT("{");
	for (int32 i = 0; i < Keys.Num(); ++i)
	{
		if (i > 0) { Out += TEXT(" "); }
		Out += Keys[i] + TEXT("=") + AoaCfgJsonValueText(Obj->TryGetField(Keys[i]));
	}
	Out += TEXT("}");
	return Out;
}

static FString AoaCfgJsonValueText(const TSharedPtr<FJsonValue>& V)
{
	if (!V.IsValid()) { return TEXT("null"); }
	switch (V->Type)
	{
	case EJson::String: return FString::Printf(TEXT("\"%s\""), *V->AsString().Left(60));
	case EJson::Boolean: return V->AsBool() ? TEXT("true") : TEXT("false");
	case EJson::Number:
	{
		const double N = V->AsNumber();
		return FMath::IsNearlyEqual(N, FMath::RoundToDouble(N), 1e-9) ? FString::Printf(TEXT("%lld"), static_cast<int64>(FMath::RoundToDouble(N))) : FString::Printf(TEXT("%.4g"), N);
	}
	case EJson::Object: return AoaCfgObjectText(V->AsObject());
	case EJson::Array: return TEXT("[array]");
	default: return TEXT("null");
	}
}

static TSharedPtr<FJsonValue> AoaCfgCloneJsonValue(const TSharedPtr<FJsonValue>& V)
{
	if (!V.IsValid()) { return MakeShared<FJsonValueNull>(); }
	switch (V->Type)
	{
	case EJson::Object:
	{
		TSharedPtr<FJsonObject> Copy = MakeShared<FJsonObject>();
		if (V->AsObject().IsValid()) { for (const auto& Pair : V->AsObject()->Values) { Copy->SetField(FString(Pair.Key), AoaCfgCloneJsonValue(Pair.Value)); } }
		return MakeShared<FJsonValueObject>(Copy);
	}
	case EJson::Array:
	{
		TArray<TSharedPtr<FJsonValue>> Copy;
		for (const TSharedPtr<FJsonValue>& E : V->AsArray()) { Copy.Add(AoaCfgCloneJsonValue(E)); }
		return MakeShared<FJsonValueArray>(Copy);
	}
	case EJson::String: return MakeShared<FJsonValueString>(V->AsString());
	case EJson::Boolean: return MakeShared<FJsonValueBoolean>(V->AsBool());
	case EJson::Number: return MakeShared<FJsonValueNumber>(V->AsNumber());
	default: return MakeShared<FJsonValueNull>();
	}
}

int32 UAoaClassicConfigEditorWidget::GetArrayElementCount(const FString& Section, const FString& Key) const
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	return Arr ? Arr->Num() : -1;
}

FString UAoaClassicConfigEditorWidget::GetArrayElementText(const FString& Section, const FString& Key, int32 Index) const
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (!Arr || !Arr->IsValidIndex(Index)) { return TEXT("invalid"); }
	return AoaCfgJsonValueText((*Arr)[Index]);
}

FString UAoaClassicConfigEditorWidget::GetArrayText(const FString& Section, const FString& Key) const
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (!Arr) { return FString::Printf(TEXT("array=0 (%s.%s)"), *Section, *Key); }
	FString Out = FString::Printf(TEXT("array=%s.%s count=%d items=["), *Section, *Key, Arr->Num());
	for (int32 i = 0; i < Arr->Num(); ++i) { if (i > 0) { Out += TEXT(", "); } Out += AoaCfgJsonValueText((*Arr)[i]); }
	Out += TEXT("]");
	return Out;
}

FString UAoaClassicConfigEditorWidget::GetArraysDump() const
{
	FString Out = FString::Printf(TEXT("arrays=%d | "), Arrays.Num());
	for (const FArrayEntry& A : Arrays)
	{
		Out += FString::Printf(TEXT("%s.%s[array<%s> %d]%s; "), *A.Section, *A.Key, *A.ElemType, A.Count, A.bDirty ? TEXT("*") : TEXT(""));
	}
	return Out;
}

FString UAoaClassicConfigEditorWidget::GetObjectFieldsText(const FString& Section, const FString& Key, int32 Index) const
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (!Arr || !Arr->IsValidIndex(Index) || !(*Arr)[Index].IsValid() || (*Arr)[Index]->Type != EJson::Object) { return TEXT("invalid"); }
	return AoaCfgObjectText((*Arr)[Index]->AsObject());
}

FString UAoaClassicConfigEditorWidget::GetObjectFieldText(const FString& Section, const FString& Key, int32 Index, const FString& Field) const
{
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (!Arr || !Arr->IsValidIndex(Index) || !(*Arr)[Index].IsValid() || (*Arr)[Index]->Type != EJson::Object) { return TEXT("invalid"); }
	const TSharedPtr<FJsonObject> Obj = (*Arr)[Index]->AsObject();
	if (!Obj.IsValid()) { return TEXT("invalid"); }
	const TSharedPtr<FJsonValue> V = Obj->TryGetField(Field);
	if (!V.IsValid()) { return TEXT("invalid"); }
	return AoaCfgJsonValueText(V);
}

FString UAoaClassicConfigEditorWidget::DevSetObjectField(const FString& Section, const FString& Key, int32 Index, const FString& Field, const FString& Value)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("objectset=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	if (!Arr->IsValidIndex(Index) || !(*Arr)[Index].IsValid() || (*Arr)[Index]->Type != EJson::Object) { return FString::Printf(TEXT("objectset=0 reason=elemento_invalido (%s.%s[%d])"), *Section, *Key, Index); }
	const TSharedPtr<FJsonObject> Obj = (*Arr)[Index]->AsObject();
	if (!Obj.IsValid() || Field.IsEmpty()) { return TEXT("objectset=0 reason=objeto_ou_campo_invalido"); }
	const TSharedPtr<FJsonValue> Cur = Obj->TryGetField(Field);
	TSharedPtr<FJsonValue> NewVal;
	if (Cur.IsValid())
	{
		if (Cur->Type == EJson::Boolean)
		{
			const FString L = Value.ToLower();
			NewVal = MakeShared<FJsonValueBoolean>(L == TEXT("1") || L == TEXT("true") || L == TEXT("sim") || L == TEXT("on"));
		}
		else if (Cur->Type == EJson::Number)
		{
			const double N = FCString::Atod(*Value);
			const bool bInt = FMath::IsNearlyEqual(Cur->AsNumber(), FMath::RoundToDouble(Cur->AsNumber()), 1e-9);
			NewVal = MakeShared<FJsonValueNumber>(bInt ? FMath::RoundToDouble(N) : N);
		}
		else if (Cur->Type == EJson::String) { NewVal = MakeShared<FJsonValueString>(Value); }
		else { return FString::Printf(TEXT("objectset=0 reason=campo_nao_escalar (%s.%s[%d].%s)"), *Section, *Key, Index, *Field); }
	}
	else
	{
		// campo novo: infere bool / numero / string a partir do texto
		const FString L = Value.ToLower();
		const bool bHasDot = Value.Contains(TEXT("."), ESearchCase::CaseSensitive);
		if (L == TEXT("true") || L == TEXT("false")) { NewVal = MakeShared<FJsonValueBoolean>(L == TEXT("true")); }
		else if (Value.IsNumeric()) { const double N = FCString::Atod(*Value); NewVal = MakeShared<FJsonValueNumber>(bHasDot ? N : FMath::RoundToDouble(N)); }
		else { NewVal = MakeShared<FJsonValueString>(Value); }
	}
	Obj->SetField(Field, NewVal);
	Arrays[AIdx].bDirty = true;
	SyncArrayMeta(Arrays[AIdx]);
	const FString Msg = FString::Printf(TEXT("objectset=ok %s.%s[%d].%s = %s"), *Section, *Key, Index, *Field, *AoaCfgJsonValueText(NewVal));
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}

FString UAoaClassicConfigEditorWidget::DevAddObjectElement(const FString& Section, const FString& Key)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("objectadd=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	// clona o primeiro objeto como template (ou cria objeto vazio se a lista estiver vazia)
	TSharedPtr<FJsonObject> NewObj = MakeShared<FJsonObject>();
	if (Arr->Num() > 0 && (*Arr)[0].IsValid() && (*Arr)[0]->Type == EJson::Object && (*Arr)[0]->AsObject().IsValid())
	{
		for (const auto& Pair : (*Arr)[0]->AsObject()->Values) { NewObj->SetField(FString(Pair.Key), AoaCfgCloneJsonValue(Pair.Value)); }
	}
	Arrays[AIdx].ElemType = TEXT("object");
	Arr->Add(MakeShared<FJsonValueObject>(NewObj));
	Arrays[AIdx].bDirty = true;
	SyncArrayMeta(Arrays[AIdx]);
	const FString Msg = FString::Printf(TEXT("objectadd=ok %s.%s count=%d last=%s"), *Section, *Key, Arr->Num(), *AoaCfgObjectText(NewObj));
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}

void UAoaClassicConfigEditorWidget::DevSetArrayMode(bool bEnable)
{
	bArrayMode = bEnable;
	Page = 0;
	SetFeedback(bArrayMode ? TEXT("Modo ARRAYS (listas) ativado.") : TEXT("Modo ESCALARES ativado."), false);
	RefreshFromModel();
}

FString UAoaClassicConfigEditorWidget::DevSetArrayElement(const FString& Section, const FString& Key, int32 Index, const FString& Value)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("arrayset=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	if (!Arr->IsValidIndex(Index)) { return FString::Printf(TEXT("arrayset=0 reason=indice_invalido (%d de %d)"), Index, Arr->Num()); }
	FArrayEntry& A = Arrays[AIdx];
	SyncArrayMeta(A);
	const FString T = A.ElemType;
	if (T == TEXT("object")) { return FString::Printf(TEXT("arrayset=0 reason=elemento_objeto (%s.%s[%d]: use objectset/DevSetObjectField <campo> <valor>)"), *Section, *Key, Index); }
	if (T == TEXT("int")) { (*Arr)[Index] = MakeShared<FJsonValueNumber>(FMath::RoundToDouble(FCString::Atod(*Value))); }
	else if (T == TEXT("float")) { (*Arr)[Index] = MakeShared<FJsonValueNumber>(FCString::Atod(*Value)); }
	else if (T == TEXT("bool"))
	{
		const FString L = Value.ToLower();
		(*Arr)[Index] = MakeShared<FJsonValueBoolean>(L == TEXT("1") || L == TEXT("true") || L == TEXT("sim") || L == TEXT("on"));
	}
	else { (*Arr)[Index] = MakeShared<FJsonValueString>(Value); }
	A.bDirty = true;
	SyncArrayMeta(A);
	const FString Msg = FString::Printf(TEXT("arrayset=ok %s.%s[%d] = %s"), *Section, *Key, Index, *AoaCfgJsonValueText((*Arr)[Index]));
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}

FString UAoaClassicConfigEditorWidget::DevAddArrayElement(const FString& Section, const FString& Key, const FString& Value)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("arrayadd=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	FArrayEntry& A = Arrays[AIdx];
	SyncArrayMeta(A);
	const FString T = A.ElemType;
	if (T == TEXT("object")) { return DevAddObjectElement(Section, Key); } // UE-CP-105: clona o primeiro objeto (ou objeto vazio)
	TSharedPtr<FJsonValue> NewVal;
	if (T == TEXT("int"))
	{
		const double N = Value.IsEmpty() ? (Arr->Num() > 0 && Arr->Last().IsValid() && Arr->Last()->Type == EJson::Number ? FMath::RoundToDouble(Arr->Last()->AsNumber()) + 1.0 : 0.0) : FMath::RoundToDouble(FCString::Atod(*Value));
		NewVal = MakeShared<FJsonValueNumber>(N);
	}
	else if (T == TEXT("float"))
	{
		const double N = Value.IsEmpty() ? (Arr->Num() > 0 && Arr->Last().IsValid() && Arr->Last()->Type == EJson::Number ? Arr->Last()->AsNumber() + 0.1 : 0.0) : FCString::Atod(*Value);
		NewVal = MakeShared<FJsonValueNumber>(N);
	}
	else if (T == TEXT("bool"))
	{
		const FString L = Value.ToLower();
		NewVal = MakeShared<FJsonValueBoolean>(L == TEXT("1") || L == TEXT("true") || L == TEXT("sim") || L == TEXT("on"));
	}
	else
	{
		const FString S = Value.IsEmpty() ? FString(TEXT("novo")) : Value;
		NewVal = MakeShared<FJsonValueString>(S);
	}
	Arr->Add(NewVal);
	A.bDirty = true;
	SyncArrayMeta(A);
	const FString Msg = FString::Printf(TEXT("arrayadd=ok %s.%s count=%d last=%s"), *Section, *Key, Arr->Num(), *AoaCfgJsonValueText(NewVal));
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}

FString UAoaClassicConfigEditorWidget::DevRemoveArrayElement(const FString& Section, const FString& Key, int32 Index)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("arrayremove=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	if (!Arr->IsValidIndex(Index)) { return FString::Printf(TEXT("arrayremove=0 reason=indice_invalido (%d de %d)"), Index, Arr->Num()); }
	Arr->RemoveAt(Index);
	Arrays[AIdx].bDirty = true;
	SyncArrayMeta(Arrays[AIdx]);
	const FString Msg = FString::Printf(TEXT("arrayremove=ok %s.%s[%d] count=%d"), *Section, *Key, Index, Arr->Num());
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}

FString UAoaClassicConfigEditorWidget::DevArrayAdjust(const FString& Section, const FString& Key, int32 Index, int32 Delta)
{
	const int32 AIdx = FindArray(Section, Key);
	TArray<TSharedPtr<FJsonValue>>* Arr = GetArrayField(Section, Key);
	if (AIdx == INDEX_NONE || !Arr) { return FString::Printf(TEXT("arrayadjust=0 reason=array_inexistente (%s.%s)"), *Section, *Key); }
	if (!Arr->IsValidIndex(Index)) { return FString::Printf(TEXT("arrayadjust=0 reason=indice_invalido (%d de %d)"), Index, Arr->Num()); }
	FArrayEntry& A = Arrays[AIdx];
	const FString T = A.ElemType;
	if (T == TEXT("object")) { return TEXT("arrayadjust=0 reason=elemento_objeto (use objectset/DevSetObjectField)"); }
	if (T == TEXT("bool"))
	{
		const bool bCur = (*Arr)[Index].IsValid() && (*Arr)[Index]->Type == EJson::Boolean ? (*Arr)[Index]->AsBool() : false;
		(*Arr)[Index] = MakeShared<FJsonValueBoolean>(!bCur);
	}
	else if (T == TEXT("int") || T == TEXT("float"))
	{
		const double Cur = (*Arr)[Index].IsValid() && (*Arr)[Index]->Type == EJson::Number ? (*Arr)[Index]->AsNumber() : 0.0;
		const double Next = T == TEXT("int") ? FMath::RoundToDouble(Cur) + Delta : Cur + Delta * 0.1;
		(*Arr)[Index] = MakeShared<FJsonValueNumber>(T == TEXT("int") ? FMath::Max(0.0, Next) : FMath::Max(0.0, Next));
	}
	else { return TEXT("arrayadjust=0 reason=elemento_string (use cfg arrayset)"); }
	A.bDirty = true;
	SyncArrayMeta(A);
	const FString Msg = FString::Printf(TEXT("arrayadjust=ok %s.%s[%d] = %s"), *Section, *Key, Index, *AoaCfgJsonValueText((*Arr)[Index]));
	SetFeedback(FString::Printf(TEXT("Lista alterada (nao salva): %s"), *Msg), false);
	RefreshFromModel();
	return Msg;
}
