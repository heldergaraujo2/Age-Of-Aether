#include "World/AoaWarehouseSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemRowCodec.h"
#include "Network/AoaGameClientSubsystem.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Stats/Stats.h"

namespace
{
	const int32 WhRawBytes = 240 * 16;
	const int32 WhSaveSize = 3872;
	const int32 WhSendSize = 3868;

	void WhPutLE16(TArray<uint8>& D, int32 Off, uint16 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); }
	void WhPutLE32(TArray<uint8>& D, int32 Off, uint32 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); D[Off + 2] = static_cast<uint8>((V >> 16) & 0xFF); D[Off + 3] = static_cast<uint8>((V >> 24) & 0xFF); }
	uint16 WhGetLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 WhGetLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }

	void WhWriteFixed(TArray<uint8>& D, int32 Off, int32 Len, const FString& S)
	{
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), Len - 1);
		if (Copy > 0) { FMemory::Memcpy(D.GetData() + Off, Utf8.Get(), Copy); }
	}

	FString WhReadFixed(const uint8* P, int32 Len)
	{
		int32 N = 0;
		while (N < Len && P[N] != 0) { ++N; }
		FString Out;
		Out.Reserve(N);
		for (int32 i = 0; i < N; ++i) { Out.AppendChar(static_cast<TCHAR>(P[i])); }
		return Out;
	}

	TSharedPtr<FJsonObject> WhReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool WhBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}

	FString WhStr(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Def;
	}

	double WhNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}
}

TStatId UAoaWarehouseSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaWarehouseSubsystem, STATGROUP_Tickables);
}

void UAoaWarehouseSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RawItems.Init(0xFF, WhRawBytes);
	StoreFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("warehouse_client.json")));
}

void UAoaWarehouseSubsystem::Deinitialize()
{
	CloseSocket();
	Super::Deinitialize();
}

void UAoaWarehouseSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	RawItems.Init(0xFF, WhRawBytes);
	ReloadConfig();
	LoadExtStore();
}

void UAoaWarehouseSubsystem::ReloadConfig()
{
	bConfigEnabled = true;
	Host = TEXT("127.0.0.1");
	Port = 0;
	ForcedAccount.Empty();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (const TSharedPtr<FJsonObject> Root = WhReadJson(Path))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("warehouse"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> W = V->AsObject();
			bConfigEnabled = WhBool(W, TEXT("enabled"), true);
			const FString H = WhStr(W, TEXT("host"), TEXT("127.0.0.1"));
			if (!H.IsEmpty()) { Host = H; }
			const int32 P = static_cast<int32>(WhNum(W, TEXT("port"), 0.0));
			if (P > 0 && P <= 65535) { Port = P; }
			const FString Acc = WhStr(W, TEXT("account"), FString());
			if (!Acc.IsEmpty()) { ForcedAccount = Acc; }
		}
	}
	if (Port == 0)
	{
		if (const UWorld* W = GetWorld())
		{
			if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
			{
				if (!GD->IsLoaded()) { const_cast<UAoaGameDataSubsystem*>(GD)->ReloadAll(); }
				const int32 CfgPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("DataServerPort"), TEXT("55960")));
				Port = (CfgPort > 0 && CfgPort <= 65535) ? CfgPort : 55960;
			}
		}
	}
	if (Port == 0) { Port = 55960; }
}

bool UAoaWarehouseSubsystem::LoadExtStore()
{
	ExtWarehouse.Reset();
	const TSharedPtr<FJsonObject> Root = WhReadJson(StoreFile);
	if (!Root.IsValid()) { return false; }
	const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("ext_warehouse"));
	const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
	if (O.IsValid())
	{
		for (const auto& Pair : O->Values)
		{
			const int32 Val = Pair.Value.IsValid() && Pair.Value->Type == EJson::Number ? static_cast<int32>(Pair.Value->AsNumber()) : 0;
			if (Val > 0) { ExtWarehouse.Add(FName(*Pair.Key), 1); }
		}
	}
	return true;
}

bool UAoaWarehouseSubsystem::SaveExtStore() const
{
	if (StoreFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TSharedRef<FJsonObject> Ext = MakeShared<FJsonObject>();
	for (const TPair<FName, int32>& Pair : ExtWarehouse) { Ext->SetNumberField(Pair.Key.ToString(), Pair.Value); }
	Root->SetObjectField(TEXT("ext_warehouse"), Ext);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(StoreFile), true);
	return FFileHelper::SaveStringToFile(Out, *StoreFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

int32 UAoaWarehouseSubsystem::GetExtWarehouse(const FString& Account) const
{
	for (const TPair<FName, int32>& Pair : ExtWarehouse)
	{
		if (Pair.Key.ToString().Equals(Account, ESearchCase::IgnoreCase)) { return Pair.Value; }
	}
	return 0;
}

int32 UAoaWarehouseSubsystem::GetUnlockedSlots(const FString& Account) const
{
	return GetExtWarehouse(Account) >= 1 ? SlotCount : BaseSlots;
}

void UAoaWarehouseSubsystem::SetAccount(const FString& InAccount)
{
	if (InAccount == ForcedAccount) { return; }
	ForcedAccount = InAccount;
	Reload();
}

FString UAoaWarehouseSubsystem::ResolveAccount(AAoaCharacter* Player) const
{
	return ResolvedAccount(Player);
}

FString UAoaWarehouseSubsystem::ResolvedAccount(AAoaCharacter* Player) const
{
	if (!ForcedAccount.IsEmpty()) { return ForcedAccount; }
	if (Player)
	{
		if (const UWorld* W = Player->GetWorld())
		{
			if (const UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>())
			{
				const FString Acc = GC->GetCurrentAccount();
				if (!Acc.IsEmpty()) { return Acc; }
			}
		}
	}
	return TEXT("teste");
}

void UAoaWarehouseSubsystem::Reload()
{
	CloseSocket();
	bLoaded = false;
	bDirty = false;
	bWantFetch = true;
	NextConnectAttempt = 0.0;
	if (bConfigEnabled) { EnsureSocket(); }
}

bool UAoaWarehouseSubsystem::EnsureSocket()
{
	if (Socket)
	{
		if (Socket->GetConnectionState() == SCS_Connected) { return true; }
		CloseSocket();
	}
	if (!bConfigEnabled) { return false; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*Host, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(Port);
	FSocket* S = SockSub->CreateSocket(NAME_Stream, TEXT("AoaWarehouseClient"), false);
	if (!S) { return false; }
	S->SetNonBlocking(false);
	if (!S->Connect(*Addr))
	{
		S->Close();
		SockSub->DestroySocket(S);
		Status = FString::Printf(TEXT("desconectado (DataServer %s:%d indisponivel)"), *Host, Port);
		return false;
	}
	S->SetNonBlocking(true);
	Socket = S;
	Buffer.Reset();
	bRegistered = false;
	bLoaded = false;
	Status = FString::Printf(TEXT("conectado a %s:%d (aguardando armazem)"), *Host, Port);
	SendServerInfo();
	SendFetch();
	return true;
}

void UAoaWarehouseSubsystem::CloseSocket()
{
	if (Socket)
	{
		Socket->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(Socket); }
		Socket = nullptr;
	}
	Buffer.Reset();
	bRegistered = false;
	if (bConfigEnabled) { Status = TEXT("desconectado"); }
}

bool UAoaWarehouseSubsystem::SendPacket(const TArray<uint8>& Data)
{
	if (!Socket || Data.Num() <= 0) { return false; }
	int32 Sent = 0;
	if (Socket->Send(Data.GetData(), Data.Num(), Sent) && Sent == Data.Num()) { return true; }
	CloseSocket();
	return false;
}

bool UAoaWarehouseSubsystem::SendServerInfo()
{
	TArray<uint8> R;
	R.SetNumZeroed(58);
	R[0] = 0xC1; R[1] = 0x3A; R[2] = 0x00; R[3] = 0;
	WhPutLE16(R, 4, 55901);
	WhWriteFixed(R, 6, 50, TEXT("AoaWarehouseClient"));
	WhPutLE16(R, 56, 900);
	return SendPacket(R);
}

bool UAoaWarehouseSubsystem::SendFetch()
{
	// SDHP_WAREHOUSE_ITEM_RECV (layout MSVC): C1 18 05 00 | index@4 | account@6(11) | WarehouseNumber@20
	TArray<uint8> R;
	R.SetNumZeroed(24);
	R[0] = 0xC1; R[1] = 0x18; R[2] = 0x05; R[3] = 0x00;
	WhPutLE16(R, 4, 1);
	const FString Acc = ForcedAccount.IsEmpty() ? FString(TEXT("teste")) : ForcedAccount;
	WhWriteFixed(R, 6, 11, Acc);
	WhPutLE32(R, 20, 0);
	bWantFetch = false;
	return SendPacket(R);
}

bool UAoaWarehouseSubsystem::SendSave()
{
	// SDHP_WAREHOUSE_ITEM_SAVE_RECV: C2 0F 20 05 30 | index@6 | account@8(11) | items@19(3840) | money@3860 | password@3864 | number@3868
	TArray<uint8> R;
	R.SetNumZeroed(WhSaveSize);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((WhSaveSize >> 8) & 0xFF);
	R[2] = static_cast<uint8>(WhSaveSize & 0xFF);
	R[3] = 0x05; R[4] = 0x30;
	WhPutLE16(R, 6, 1);
	const FString Acc = ForcedAccount.IsEmpty() ? FString(TEXT("teste")) : ForcedAccount;
	WhWriteFixed(R, 8, 11, Acc);
	FMemory::Memcpy(R.GetData() + 19, RawItems.GetData(), FMath::Min(RawItems.Num(), WhRawBytes));
	WhPutLE32(R, 3860, static_cast<uint32>(FMath::Clamp<int64>(Money, 0, 0xFFFFFFFFLL)));
	WhPutLE32(R, 3864, static_cast<uint32>(FMath::Max(0, Password)));
	WhPutLE32(R, 3868, 0);
	if (!SendPacket(R)) { ++CounterErrors; return false; }
	++CounterSaved;
	bDirty = false;
	return true;
}

void UAoaWarehouseSubsystem::HandlePacket(const uint8* P, int32 Size, uint8 Head)
{
	++CounterFrames;
	const uint8 Type = P[0];
	if (Head == 0x00 && Size >= 8)
	{
		bRegistered = P[3] == 1;
		return;
	}
	if (Head != 0x05) { return; }
	const uint8 Sub = (Type == 0xC2 || Type == 0xC4) ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF);
	if (Sub == 0x01 && Type == 0xC1 && Size >= 18)
	{
		// WarehouseFree: conta ainda sem armazem -> inicializa vazio (0xFF) como no DataServer original
		RawItems.Init(0xFF, WhRawBytes);
		Money = 0; Password = 0;
		bLoaded = true;
		++CounterFreeCreated;
		Status = FString::Printf(TEXT("conectado a %s:%d | armazem NOVO (vazio) | conta=%s"), *Host, Port, *WhReadFixed(P + 6, 11));
		LastResult = FString::Printf(TEXT("warehouse=new account=%s"), *WhReadFixed(P + 6, 11));
		return;
	}
	if (Sub == 0x00 && Type == 0xC2 && Size >= WhSendSize)
	{
		// WarehouseItemSend: items@19 (3840), money@3860, password@3864 (WORD)
		FMemory::Memcpy(RawItems.GetData(), P + 19, WhRawBytes);
		Money = WhGetLE32(P + 3860);
		Password = WhGetLE16(P + 3864);
		bLoaded = true;
		++CounterFetched;
		Status = FString::Printf(TEXT("conectado a %s:%d | armazem carregado | conta=%s money=%lld pw=%d"), *Host, Port, *WhReadFixed(P + 8, 11), Money, Password);
		LastResult = FString::Printf(TEXT("warehouse=loaded account=%s money=%lld"), *WhReadFixed(P + 8, 11), Money);
		return;
	}
}

void UAoaWarehouseSubsystem::PollSocket()
{
	if (!Socket) { return; }
	uint8 Buf[8192];
	bool bClosed = false;
	for (int32 k = 0; k < 16; ++k)
	{
		int32 BytesRead = 0;
		if (!Socket->Recv(Buf, sizeof(Buf), BytesRead))
		{
			if (Socket->GetConnectionState() != SCS_Connected) { bClosed = true; }
			break;
		}
		if (BytesRead <= 0) { break; }
		Buffer.Append(Buf, BytesRead);
		int32 Offset = 0;
		while (true)
		{
			const int32 Remaining = Buffer.Num() - Offset;
			if (Remaining < 3) { break; }
			const uint8* P = Buffer.GetData() + Offset;
			const uint8 Type = P[0];
			int32 Size = 0;
			uint8 Head = 0;
			if (Type == 0xC1 || Type == 0xC3) { Size = P[1]; Head = P[2]; }
			else if (Type == 0xC2 || Type == 0xC4)
			{
				if (Remaining < 4) { break; }
				Size = (static_cast<int32>(P[1]) << 8) | P[2];
				Head = P[3];
			}
			else { Buffer.RemoveAt(0, Buffer.Num()); break; }
			if (Size < 4 || Size > 8192) { Buffer.RemoveAt(0, Buffer.Num()); break; }
			if (Remaining < Size) { break; }
			HandlePacket(P, Size, Head);
			Offset += Size;
		}
		if (Offset > 0) { Buffer.RemoveAt(0, Offset); }
	}
	if (bClosed) { CloseSocket(); bLoaded = false; }
}

void UAoaWarehouseSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bConfigEnabled) { return; }
	const double Now = FPlatformTime::Seconds();
	if (!Socket && Now >= NextConnectAttempt)
	{
		NextConnectAttempt = Now + 2.0;
		if (EnsureSocket()) { NextConnectAttempt = Now + 2.0; }
	}
	PollSocket();
	if (bWantFetch && Socket && bRegistered) { SendFetch(); }
	if (bDirty && bLoaded && Socket) { SendSave(); }
}

// ---------------------------------------------------------------- registro de itens (16 bytes/celula)

int32 UAoaWarehouseSubsystem::DefToItemId(FName DefinitionId)
{
	const FString S = DefinitionId.ToString();
	if (!S.StartsWith(TEXT("mu."))) { return -1; }
	return FCString::Atoi(*S.Mid(3));
}

FName UAoaWarehouseSubsystem::ItemIdToDef(int32 ItemId)
{
	return FAoaItemRegistry::OriginalDefinitionId(ItemId);
}

bool UAoaWarehouseSubsystem::GetSlotInfo(int32 Slot, FAoaWarehouseSlotInfo& Out) const
{
	if (Slot < 0 || Slot >= SlotCount || Slot * 16 + 15 >= RawItems.Num()) { return false; }
	const uint8* Rec = RawItems.GetData() + Slot * 16;
	Out = FAoaWarehouseSlotInfo();
	Out.Slot = Slot;
	if (AoaItemRow::IsEmpty(Rec)) { Out.bEmpty = true; return true; }
	const int32 ItemId = WhGetLE16(Rec);
	const int32 Qty = Rec[2] == 0 ? 1 : Rec[2];
	const FName DefId = ItemIdToDef(ItemId);
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
	Out.bEmpty = false;
	Out.ItemId = ItemId;
	Out.DefinitionId = DefId.ToString();
	Out.Name = Def ? Def->DisplayName.ToString() : FString::Printf(TEXT("Item %d"), ItemId);
	Out.Quantity = Qty;
	Out.Width = Def ? FMath::Clamp(Def->WidthCells, 1, 8) : 1;
	Out.Height = Def ? FMath::Clamp(Def->HeightCells, 1, 8) : 1;
	AoaItemRow::Decode(Rec, Out.Enhancement);
	Out.EnhancementText = AoaItemRow::EnhancementText(Out.Enhancement);
	return true;
}

bool UAoaWarehouseSubsystem::CellOccupied(int32 Slot, int32 MaxSlots) const
{
	const int32 TX = Slot % RowSize, TY = Slot / RowSize;
	for (int32 S = 0; S < FMath::Min(MaxSlots, SlotCount); ++S)
	{
		const uint8* Rec = RawItems.GetData() + S * 16;
		if (AoaItemRow::IsEmpty(Rec)) { continue; }
		FAoaWarehouseSlotInfo Info;
		if (!GetSlotInfo(S, Info)) { continue; }
		const int32 AX = S % RowSize, AY = S / RowSize;
		if (TX >= AX && TX < AX + Info.Width && TY >= AY && TY < AY + Info.Height) { return true; }
	}
	return false;
}

bool UAoaWarehouseSubsystem::FindFreeAnchor(const FAoaItemDefinition& Def, int32 MaxSlots, int32& OutSlot) const
{
	const int32 MaxRows = FMath::Max(1, FMath::Min(MaxSlots, SlotCount) / RowSize);
	const int32 W = FMath::Clamp(Def.WidthCells, 1, RowSize);
	const int32 H = FMath::Clamp(Def.HeightCells, 1, MaxRows);
	for (int32 Y = 0; Y <= MaxRows - H; ++Y)
	{
		for (int32 X = 0; X <= RowSize - W; ++X)
		{
			bool bBlocked = false;
			for (int32 DY = 0; DY < H && !bBlocked; ++DY)
			{
				for (int32 DX = 0; DX < W; ++DX)
				{
					if (CellOccupied((Y + DY) * RowSize + (X + DX), MaxSlots)) { bBlocked = true; break; }
				}
			}
			if (!bBlocked) { OutSlot = Y * RowSize + X; return true; }
		}
	}
	return false;
}

TArray<FAoaWarehouseSlotInfo> UAoaWarehouseSubsystem::GetSlots(const FString& Account, int32 Page) const
{
	TArray<FAoaWarehouseSlotInfo> Out;
	const int32 Start = Page == 0 ? 0 : BaseSlots;
	const int32 Count = Page == 0 ? BaseSlots : (SlotCount - BaseSlots);
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Slot = Start + i;
		FAoaWarehouseSlotInfo Info;
		if (GetSlotInfo(Slot, Info) && !Info.bEmpty) { Out.Add(Info); }
	}
	return Out;
}

FString UAoaWarehouseSubsystem::GetSlotsText(int32 Page, AAoaCharacter* Player) const
{
	const FString Acc = ResolvedAccount(Player);
	const int32 Unlocked = GetUnlockedSlots(Acc);
	if (Page == 1 && Unlocked <= BaseSlots) { return TEXT("page=2 locked (requer Vault Expansion Certificate mu.7331)"); }
	const TArray<FAoaWarehouseSlotInfo> Slots = GetSlots(Acc, Page);
	FString Out = FString::Printf(TEXT("account=%s page=%d unlocked=%d loaded=%d items=%d | "), *Acc, Page + 1, Unlocked, bLoaded ? 1 : 0, Slots.Num());
	for (const FAoaWarehouseSlotInfo& S : Slots)
	{
		if (S.EnhancementText.IsEmpty()) { Out += FString::Printf(TEXT("slot=%d %s(mu.%d) x%d; "), S.Slot, *S.Name, S.ItemId, S.Quantity); }
		else { Out += FString::Printf(TEXT("slot=%d %s(mu.%d) x%d [%s]; "), S.Slot, *S.Name, S.ItemId, S.Quantity, *S.EnhancementText); }
	}
	return Out;
}

FString UAoaWarehouseSubsystem::DepositItem(AAoaCharacter* Player, const FGuid& InstanceId)
{
	if (!bConfigEnabled) { LastResult = TEXT("deposit=0 reason=warehouse_desabilitado"); return LastResult; }
	if (!bLoaded) { LastResult = TEXT("deposit=0 reason=armazem_nao_carregado"); ++CounterErrors; return LastResult; }
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	const FAoaItemInstance* Inst = Inv ? Inv->FindById(InstanceId) : nullptr;
	const FAoaItemDefinition* Def = Inst ? FAoaItemRegistry::Find(Inst->DefinitionId) : nullptr;
	if (!Inv || !Inst || !Def) { LastResult = TEXT("deposit=0 reason=item_nao_encontrado_no_inventario"); ++CounterErrors; return LastResult; }
	const int32 ItemId = DefToItemId(Inst->DefinitionId);
	if (ItemId < 0) { LastResult = FString::Printf(TEXT("deposit=0 reason=item_nao_original (%s)"), *Inst->DefinitionId.ToString()); ++CounterErrors; return LastResult; }
	if (Inst->Quantity > 255) { LastResult = TEXT("deposit=0 reason=quantidade>255"); ++CounterErrors; return LastResult; }
	const FString Acc = ResolvedAccount(Player);
	const int32 MaxSlots = GetUnlockedSlots(Acc);
	int32 Anchor = -1;
	if (!FindFreeAnchor(*Def, MaxSlots, Anchor))
	{
		LastResult = FString::Printf(TEXT("deposit=0 reason=armazem_cheio (%d celulas)"), MaxSlots);
		++CounterErrors;
		return LastResult;
	}
	const int32 Qty = Inst->Quantity;
	const FAoaItemEnhancement EnhCopy = Inst->Enhancement;
	const FAoaInvResult R = Inv->TryRemove(InstanceId, Qty);
	if (!R.bSuccess) { LastResult = FString::Printf(TEXT("deposit=0 reason=%s"), *R.Detail); ++CounterErrors; return LastResult; }
	uint8* Rec = RawItems.GetData() + Anchor * 16;
	AoaItemRow::Encode(Rec, ItemId, Qty, EnhCopy);
	bDirty = true;
	++CounterDeposits;
	const bool bSent = SendSave();
	const FString EnhText = AoaItemRow::EnhancementText(EnhCopy);
	LastResult = FString::Printf(TEXT("deposit=ok account=%s slot=%d item=mu.%d (%s) x%d%s saved=%d"), *Acc, Anchor, ItemId, *Def->DisplayName.ToString(), Qty,
		EnhText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *EnhText), bSent ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Warehouse]: %s"), *LastResult);
	if (Player) { Player->Notify(FString::Printf(TEXT("Armazem: %s guardado (slot %d)"), *Def->DisplayName.ToString(), Anchor), 3.f); }
	return LastResult;
}

FString UAoaWarehouseSubsystem::DepositInventoryIndex(AAoaCharacter* Player, int32 Index)
{
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { LastResult = TEXT("deposit=0 reason=sem_inventario"); return LastResult; }
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(Index)) { LastResult = FString::Printf(TEXT("deposit=0 reason=indice_invalido (%d de %d)"), Index, Snap.Items.Num()); ++CounterErrors; return LastResult; }
	return DepositItem(Player, Snap.Items[Index].InstanceId);
}

FString UAoaWarehouseSubsystem::WithdrawSlot(AAoaCharacter* Player, int32 Slot)
{
	if (!bLoaded) { LastResult = TEXT("withdraw=0 reason=armazem_nao_carregado"); ++CounterErrors; return LastResult; }
	FAoaWarehouseSlotInfo Info;
	if (!GetSlotInfo(Slot, Info)) { LastResult = TEXT("withdraw=0 reason=slot_invalido"); ++CounterErrors; return LastResult; }
	if (Info.bEmpty) { LastResult = FString::Printf(TEXT("withdraw=0 reason=slot_vazio (%d)"), Slot); ++CounterErrors; return LastResult; }
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { LastResult = TEXT("withdraw=0 reason=sem_inventario"); ++CounterErrors; return LastResult; }
	const FName DefId = FName(*Info.DefinitionId);
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
	if (!Def) { LastResult = FString::Printf(TEXT("withdraw=0 reason=item mu.%d nao registrado"), Info.ItemId); ++CounterErrors; return LastResult; }
	FGuid OutId;
	FAoaInvResult R;
	if (!Def->IsStackable())
	{
		R = Inv->TryAddEx(DefId, Info.Enhancement, -1, -1, &OutId);
	}
	else
	{
		R = Inv->TryAdd(DefId, Info.Quantity, -1, -1, OutId);
	}
	if (!R.bSuccess) { LastResult = FString::Printf(TEXT("withdraw=0 reason=inventario_sem_espaco (%s)"), *R.Detail); ++CounterErrors; return LastResult; }
	AoaItemRow::Clear(RawItems.GetData() + Slot * 16);
	bDirty = true;
	++CounterWithdraws;
	const bool bSent = SendSave();
	LastResult = FString::Printf(TEXT("withdraw=ok slot=%d item=mu.%d (%s) x%d%s saved=%d"), Slot, Info.ItemId, *Info.Name, Info.Quantity,
		Info.EnhancementText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *Info.EnhancementText), bSent ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Warehouse]: %s"), *LastResult);
	if (Player) { Player->Notify(FString::Printf(TEXT("Armazem: %s retirado (slot %d)"), *Info.Name, Slot), 3.f); }
	return LastResult;
}

FString UAoaWarehouseSubsystem::ExpandWarehouse(AAoaCharacter* Player)
{
	const FString Acc = ResolvedAccount(Player);
	if (GetExtWarehouse(Acc) >= 1)
	{
		LastResult = FString::Printf(TEXT("expand=0 account=%s reason=armazem_ja_expandido (ExtWarehouse=1)"), *Acc);
		return LastResult;
	}
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { LastResult = TEXT("expand=0 reason=sem_inventario"); return LastResult; }
	FGuid FoundId;
	bool bFound = false;
	for (const FAoaItemInstance& Inst : Inv->QuerySnapshot().Items)
	{
		if (Inst.DefinitionId.ToString().Equals(TEXT("mu.7331"), ESearchCase::IgnoreCase)) { FoundId = Inst.InstanceId; bFound = true; break; }
	}
	if (!bFound)
	{
		LastResult = TEXT("expand=0 reason=item_ausente (requer Vault Expansion Certificate mu.7331)");
		return LastResult;
	}
	const FAoaInvResult R = Inv->TryRemove(FoundId, 1);
	if (!R.bSuccess) { LastResult = FString::Printf(TEXT("expand=0 reason=%s"), *R.Detail); return LastResult; }
	ExtWarehouse.Add(FName(*Acc), 1);
	SaveExtStore();
	LastResult = FString::Printf(TEXT("expand=ok account=%s extWarehouse=1 unlockedSlots=%d consumed=mu.7331"), *Acc, GetUnlockedSlots(Acc));
	if (Player) { Player->Notify(TEXT("Armazem expandido: pagina 2 liberada (120..239)"), 3.5f); }
	return LastResult;
}

void UAoaWarehouseSubsystem::ApplyServerExtWarehouse(const FString& Account, int32 InExtWarehouse)
{
	if (Account.IsEmpty()) { return; }
	const int32 Use = InExtWarehouse > 0 ? 1 : 0;
	if (GetExtWarehouse(Account) != Use)
	{
		ExtWarehouse.Add(FName(*Account), Use);
		SaveExtStore();
	}
	LastResult = FString::Printf(TEXT("applyserver account=%s extWarehouse=%d unlockedSlots=%d"), *Account, Use, GetUnlockedSlots(Account));
}

FString UAoaWarehouseSubsystem::GrantExpandItem(AAoaCharacter* Player)
{
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { LastResult = TEXT("grant=0 reason=sem_inventario"); return LastResult; }
	FGuid OutId;
	const FAoaInvResult R = Inv->TryAdd(TEXT("mu.7331"), 1, -1, -1, OutId);
	LastResult = R.bSuccess ? TEXT("grant=ok item=mu.7331 (Vault Expansion Certificate) qty=1") : FString::Printf(TEXT("grant=0 reason=%s"), *R.Detail);
	return LastResult;
}

FString UAoaWarehouseSubsystem::GetCounters() const
{
	return FString::Printf(TEXT("frames=%d fetched=%d freeCreated=%d saved=%d deposits=%d withdraws=%d errors=%d"), CounterFrames, CounterFetched, CounterFreeCreated, CounterSaved, CounterDeposits, CounterWithdraws, CounterErrors);
}

FString UAoaWarehouseSubsystem::GetSummary(AAoaCharacter* Player) const
{
	const FString Acc = ResolvedAccount(Player);
	int32 Items = 0;
	for (int32 S = 0; S < SlotCount; ++S)
	{
		const uint8* Rec = RawItems.GetData() + S * 16;
		if (!AoaItemRow::IsEmpty(Rec)) { ++Items; }
	}
	return FString::Printf(TEXT("enabled=%d connected=%d loaded=%d account=%s host=%s:%d unlockedSlots=%d extWarehouse=%d items=%d money=%lld | %s | last=%s"),
		bConfigEnabled ? 1 : 0, Socket ? 1 : 0, bLoaded ? 1 : 0, *Acc, *Host, Port, GetUnlockedSlots(Acc), GetExtWarehouse(Acc), Items, Money, *GetCounters(), *LastResult);
}
