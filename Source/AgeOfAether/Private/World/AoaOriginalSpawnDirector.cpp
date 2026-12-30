#include "World/AoaOriginalSpawnDirector.h"
#include "World/AoaOriginalMapLibrary.h"
#include "World/AoaMonsterSpawner.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Data/AoaGameDataSubsystem.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonObject> ReadRuntime()
	{
		TSharedPtr<FJsonObject> Root;
		FString Text;
		const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool RtBool(const TSharedPtr<FJsonObject>& GS, const TCHAR* Key, bool Default)
	{
		if (!GS.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = GS->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	double RtNum(const TSharedPtr<FJsonObject>& GS, const TCHAR* Key, double Default)
	{
		if (!GS.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = GS->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}

	void TokenizeName(const FString& In, TArray<FString>& OutWords)
	{
		FString W;
		auto Flush = [&]()
		{
			if (W.Len() >= 3)
			{
				const FString L = W.ToLower();
				if (L != TEXT("the") && L != TEXT("and") && L != TEXT("of")) { OutWords.Add(L); }
			}
			W.Empty();
		};
		for (const TCHAR C : In)
		{
			if (FChar::IsAlnum(C)) { W.AppendChar(FChar::ToLower(C)); }
			else { Flush(); }
		}
		Flush();
	}
}

void UAoaOriginalSpawnDirector::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LastReport = TEXT("nenhum spawn original instanciado");
}

void UAoaOriginalSpawnDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	ApplyRuntimeConfig();
}

void UAoaOriginalSpawnDirector::Deinitialize()
{
	SpawnedActors.Reset();
	Super::Deinitialize();
}

int32 UAoaOriginalSpawnDirector::ApplyRuntimeConfig()
{
	const TSharedPtr<FJsonObject> Root = ReadRuntime();
	if (!Root.IsValid()) { return 0; }
	const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("game_server"));
	const TSharedPtr<FJsonObject> GS = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
	const int32 DefaultMap = FMath::RoundToInt(RtNum(GS, TEXT("default_map"), 0));
	const bool bLegacyAuto = RtBool(GS, TEXT("auto_spawn_from_monster_set_base"), false);
	// UE-CP-120: no jogo normal (sem comandos dev) os NPCs originais (inclui Hanzo loja 0 / armadura Dragon)
	// e os monstros dos mapas devem existir por padrao. Flags editaveis em runtime.json -> game_server.
	const bool bAutoMonsters = bLegacyAuto || RtBool(GS, TEXT("auto_spawn_monsters"), true);
	const bool bSpawnNpcsCfg = RtBool(GS, TEXT("spawn_npcs"), true);
	const bool bAutoNpcs = RtBool(GS, TEXT("auto_spawn_npcs"), bSpawnNpcsCfg) && bSpawnNpcsCfg;
	const float Density = static_cast<float>(RtNum(GS, TEXT("spawn_density"), 0.25));
	const int32 MaxSpawners = FMath::RoundToInt(RtNum(GS, TEXT("max_spawners"), 8));
	int32 Total = 0;
	if (bAutoNpcs || bAutoMonsters)
	{
		TArray<int32> Maps;
		const TArray<TSharedPtr<FJsonValue>>* MapArr = nullptr;
		if (GS.IsValid() && GS->TryGetArrayField(TEXT("auto_spawn_maps"), MapArr) && MapArr)
		{
			for (const TSharedPtr<FJsonValue>& MV : *MapArr)
			{
				if (MV.IsValid() && MV->Type == EJson::Number) { Maps.AddUnique(FMath::RoundToInt(MV->AsNumber())); }
			}
		}
		if (Maps.Num() == 0)
		{
			// padrao: mapas originais presentes no Mundo Aberto (0 Lorencia, 1 Dungeon, 2 Devias, 3 Noria, 8 Tarkan)
			static const int32 DefaultMaps[5] = { 0, 1, 2, 3, 8 };
			for (int32 M : DefaultMaps) { Maps.AddUnique(M); }
			if (!Maps.Contains(DefaultMap)) { Maps.AddUnique(DefaultMap); }
		}
		ClearOriginalSpawns();
		FString Combined;
		for (const int32 MapNum : Maps)
		{
			if (!UAoaOriginalMapLibrary::IsOriginalMapMapped(MapNum)) { continue; }
			const int32 N = SpawnOriginalMapInternal(MapNum, Density, MaxSpawners, bAutoNpcs, bAutoMonsters);
			Total += FMath::Max(0, N);
			Combined += FString::Printf(TEXT("[map %d] %s\n"), MapNum, *LastReport);
		}
		if (!Combined.IsEmpty()) { LastReport = Combined; }
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalSpawn]: auto config npcs=%d monsters=%d maps=%d totalSpawners=%d | %s"),
			bAutoNpcs ? 1 : 0, bAutoMonsters ? 1 : 0, Maps.Num(), Total, *LastReport.Left(1500));
		return Total;
	}
	// fallback legado: mordomos Gens (543/544) fisicos no PIE via spawns.json (Lorencia 144,125 / 144,129)
	if (!bAutoNpcs && RtBool(GS, TEXT("spawn_gens_stewards"), true))
	{
		TArray<int32> Classes;
		Classes.AddUnique(FMath::RoundToInt(RtNum(GS, TEXT("npc_talk_duprian_class"), 543)));
		Classes.AddUnique(FMath::RoundToInt(RtNum(GS, TEXT("npc_talk_vanert_class"), 544)));
		const int32 MapToUse = FMath::RoundToInt(RtNum(GS, TEXT("spawn_gens_stewards_map"), static_cast<double>(DefaultMap)));
		Total += FMath::Max(0, SpawnConfiguredTalkNpcs(MapToUse, Classes));
	}
	return Total;
}

int32 UAoaOriginalSpawnDirector::SpawnConfiguredTalkNpcs(int32 MapNumber, const TArray<int32>& Classes)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	LastSpawnedTalkNpcs = 0;
	if (!World || !GD) { return 0; }
	FVector Center; FString MapName;
	if (!UAoaOriginalMapLibrary::GetOriginalMapCenter(MapNumber, Center, MapName))
	{
		LastReport = FString::Printf(TEXT("talkNpcs map=%d nao existe no mundo Unreal atual (mapeados: %s)"), MapNumber, *UAoaOriginalMapLibrary::DescribeMappedMaps());
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalSpawn]: %s"), *LastReport);
		return 0;
	}
	const TArray<FAoaGameSpawnRecord> All = GD->GetSpawnsForMap(MapNumber);
	int32 Count = 0;
	FString Details;
	for (const FAoaGameSpawnRecord& Rec : All)
	{
		if (Rec.bInvasion || !Classes.Contains(Rec.MonsterIndex)) { continue; }
		if (Count >= 8) { break; }
		FAoaGameMonsterRecord Mon;
		if (!GD->FindMonster(Rec.MonsterIndex, Mon)) { continue; }
		FVector Loc;
		if (!UAoaOriginalMapLibrary::MuTileToWorld(MapNumber, Rec.X, Rec.Y, Loc)) { continue; }
		Loc.Z = ResolveGroundZ(Loc, nullptr);
		// evita duplicar se ja existe um NPC dessa classe na mesma posicao
		bool bExists = false;
		for (TActorIterator<AAoaMerchantActor> It(World); It; ++It)
		{
			if (It->IsNpcTalk() && It->NpcTalkClass == Rec.MonsterIndex && FVector::DistSquared(It->GetActorLocation(), Loc) < FMath::Square(150.f)) { bExists = true; break; }
		}
		if (bExists) { continue; }
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAoaMerchantActor* Npc = World->SpawnActor<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Loc, FRotator(0.f, static_cast<float>((Rec.Dir % 8) * 45), 0.f), SP);
		if (!Npc) { continue; }
		Npc->Tags.AddUnique(TEXT("AoaOrigSpawn"));
		if (!Npc->ConfigureFromOriginalNpcTalk(Rec.MonsterIndex)) { Npc->Destroy(); continue; }
		SpawnedActors.Add(Npc);
		++Count;
		Details += FString::Printf(TEXT("TALK %s class=%d @mu(%d,%d)->(%.0f,%.0f,%.0f); "), *Mon.Name, Rec.MonsterIndex, Rec.X, Rec.Y, Loc.X, Loc.Y, Loc.Z);
	}
	LastSpawnedTalkNpcs = Count;
	LastReport = FString::Printf(TEXT("talkNpcs map=%d(%s) spawned=%d | %s"), MapNumber, *MapName, Count, *Details.Left(500));
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalSpawn]: %s"), *LastReport);
	return Count;
}

float UAoaOriginalSpawnDirector::ResolveGroundZ(const FVector& WorldXY, const AActor* IgnoreActor) const
{
	UWorld* World = GetWorld();
	if (!World) { return 300.f; }
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaOrigSpawnGround), false, IgnoreActor);
	const FVector Start(WorldXY.X, WorldXY.Y, 4000.f);
	const FVector End(WorldXY.X, WorldXY.Y, -4000.f);
	for (int32 i = 0; i < 12; ++i)
	{
		if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)) { break; }
		AActor* HitActor = Hit.GetActor();
		if (HitActor && HitActor->ActorHasTag(TEXT("AoaGround"))) { return Hit.ImpactPoint.Z + 2.f; }
		Params.AddIgnoredActor(HitActor);
	}
	return 300.f;
}

int32 UAoaOriginalSpawnDirector::FindOriginalShopForNpc(const UAoaGameDataSubsystem* GD, const FString& NpcName) const
{
	if (!GD) { return -1; }
	TArray<FString> NpcWords;
	TokenizeName(NpcName, NpcWords);
	if (NpcWords.Num() == 0) { return -1; }
	int32 BestShop = -1;
	int32 BestScore = 0;
	for (int32 Id = 0; Id < GD->GetShopCount(); ++Id)
	{
		FAoaGameShopRecord Shop;
		if (!GD->FindShop(Id, Shop)) { continue; }
		TArray<FString> ShopWords;
		TokenizeName(Shop.Name, ShopWords);
		int32 Score = 0;
		for (const FString& W : NpcWords)
		{
			if (ShopWords.Contains(W)) { ++Score; }
		}
		if (Score > BestScore) { BestScore = Score; BestShop = Id; }
	}
	return BestScore >= 1 ? BestShop : -1;
}

int32 UAoaOriginalSpawnDirector::SpawnOriginalMap(int32 MapNumber, float Density, int32 MaxSpawners, bool bSpawnNpcs, bool bSpawnMonsters)
{
	ClearOriginalSpawns();
	return SpawnOriginalMapInternal(MapNumber, Density, MaxSpawners, bSpawnNpcs, bSpawnMonsters);
}

int32 UAoaOriginalSpawnDirector::SpawnOriginalMapInternal(int32 MapNumber, float Density, int32 MaxSpawners, bool bSpawnNpcs, bool bSpawnMonsters)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!World || !GD) { return 0; }
	FVector Center; FString MapName;
	if (!UAoaOriginalMapLibrary::GetOriginalMapCenter(MapNumber, Center, MapName))
	{
		LastReport = FString::Printf(TEXT("map=%d nao existe no mundo Unreal atual (mapeados: %s)"), MapNumber, *UAoaOriginalMapLibrary::DescribeMappedMaps());
		return -1;
	}
	Density = FMath::Clamp(Density, 0.05f, 1.0f);
	MaxSpawners = FMath::Clamp(MaxSpawners, 1, 128);
	const TArray<FAoaGameSpawnRecord> All = GD->GetSpawnsForMap(MapNumber);
	int32 CountSpawners = 0, CountEnemies = 0, CountNpcs = 0, SkipNpc = 0, SkipMon = 0, SkipInv = 0, SkipNoShop = 0, MonsterSpawners = 0;
	FString Details;
	for (const FAoaGameSpawnRecord& Rec : All)
	{
		if (Rec.bInvasion) { ++SkipInv; continue; }
		FAoaGameMonsterRecord Mon;
		if (!GD->FindMonster(Rec.MonsterIndex, Mon)) { ++SkipMon; continue; }
		const bool bNpc = Rec.MonsterIndex >= 200;
		if (bNpc)
		{
			if (!bSpawnNpcs) { continue; }
			const int32 ShopId = FindOriginalShopForNpc(GD, Mon.Name);
			// UE-CP-099: NPCs de dialogo NpcTalk original sem loja (Leo 371 / Papai Noel 465 / mordomos Gens 543-544)
			const bool bNpcTalk = (Rec.MonsterIndex == 371 || Rec.MonsterIndex == 465 || Rec.MonsterIndex == 543 || Rec.MonsterIndex == 544);
			if (ShopId < 0 && !bNpcTalk) { ++SkipNoShop; continue; }
			FVector Loc;
			if (!UAoaOriginalMapLibrary::MuTileToWorld(MapNumber, Rec.X, Rec.Y, Loc)) { continue; }
			Loc.Z = ResolveGroundZ(Loc, nullptr);
			// evita duplicar NPC ja existente na mesma posicao (ex.: ApplyRuntimeConfig chamado 2x)
			bool bExists = false;
			for (TActorIterator<AAoaMerchantActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("AoaOrigSpawn")) && FVector::DistSquared(It->GetActorLocation(), Loc) < FMath::Square(120.f)) { bExists = true; break; }
			}
			if (bExists) { continue; }
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AAoaMerchantActor* Npc = World->SpawnActor<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Loc, FRotator(0.f, 180.f, 0.f), SP);
			if (!Npc) { continue; }
			Npc->Tags.AddUnique(TEXT("AoaOrigSpawn"));
			const bool bConfigured = (ShopId < 0) ? Npc->ConfigureFromOriginalNpcTalk(Rec.MonsterIndex) : Npc->ConfigureFromOriginalShop(ShopId);
			if (!bConfigured) { Npc->Destroy(); ++SkipNpc; continue; }
			SpawnedActors.Add(Npc);
			++CountNpcs; ++CountSpawners;
			Details += FString::Printf(TEXT("NPC %s %s @mu(%d,%d)->(%.0f,%.0f,%.0f); "), *Mon.Name,
				ShopId >= 0 ? *FString::Printf(TEXT("shop=%d"), ShopId) : *FString::Printf(TEXT("npctalk=%d"), Rec.MonsterIndex),
				Rec.X, Rec.Y, Loc.X, Loc.Y, Loc.Z);
			continue;
		}
		if (!bSpawnMonsters) { continue; }
		// UE-CP-120: o limite max_spawners vale para spawners de MONSTROS; NPCs nao consomem esse orcamento.
		if (MonsterSpawners >= MaxSpawners) { continue; }
		int32 Cx = Rec.X, Cy = Rec.Y;
		float Radius = FMath::Clamp(Rec.Range * 100.f, 80.f, 500.f);
		int32 Alive = 1;
		if (Rec.bArea)
		{
			Cx = (Rec.X + Rec.EndX) / 2;
			Cy = (Rec.Y + Rec.EndY) / 2;
			const float HalfW = FMath::Abs(Rec.EndX - Rec.X) * 50.f;
			const float HalfH = FMath::Abs(Rec.EndY - Rec.Y) * 50.f;
			Radius = FMath::Clamp(FMath::Sqrt(HalfW * HalfW + HalfH * HalfH) * 0.45f, 150.f, 1800.f);
			Alive = FMath::Clamp(FMath::RoundToInt(Rec.Quantity * Density), 1, 4);
		}
		FVector Loc;
		if (!UAoaOriginalMapLibrary::MuTileToWorld(MapNumber, Cx, Cy, Loc)) { continue; }
		Loc.Z = ResolveGroundZ(Loc, nullptr);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAoaMonsterSpawner* Spawner = World->SpawnActor<AAoaMonsterSpawner>(AAoaMonsterSpawner::StaticClass(), Loc, FRotator::ZeroRotator, SP);
		if (!Spawner) { continue; }
		Spawner->Tags.AddUnique(TEXT("AoaOrigSpawn"));
		Spawner->bSpawnOnBeginPlay = false;
		Spawner->MaxAlive = Alive;
		Spawner->SpawnRadiusCm = Radius;
		Spawner->SpawnSeed = 1000 + CountSpawners * 97 + Rec.MonsterIndex * 7;
		if (!Spawner->ConfigureFromOriginalMonster(Rec.MonsterIndex)) { Spawner->Destroy(); ++SkipMon; continue; }
		SpawnedActors.Add(Spawner);
		++MonsterSpawners;
		for (int32 k = 0; k < Alive; ++k)
		{
			if (AAoaEnemyActor* E = Spawner->SpawnOne())
			{
				E->Tags.AddUnique(TEXT("AoaOrigSpawn"));
				SpawnedActors.Add(E);
				++CountEnemies;
			}
		}
		++CountSpawners;
		Details += FString::Printf(TEXT("MON %s x%d @mu(%d,%d)->(%.0f,%.0f,%.0f) r=%.0f; "), *Mon.Name, Alive, Cx, Cy, Loc.X, Loc.Y, Loc.Z, Radius);
	}
	// UE-CP-120: NPC Mestre das Magias (runtime.json -> spell_shop) no mapa configurado (default Lorencia)
	const int32 SpellMentors = SpawnSpellMentorInternal(MapNumber);
	if (SpellMentors > 0)
	{
		CountNpcs += SpellMentors;
		++CountSpawners;
		Details += FString::Printf(TEXT("SPELL_MENTOR x%d; "), SpellMentors);
	}
	LastSpawnedNpc = CountNpcs; LastSpawnedSpawners = CountSpawners; LastSpawnedEnemies = CountEnemies;
	LastSkippedNpcs = SkipNoShop + SkipNpc; LastSkippedMonsters = SkipMon; LastMapName = MapName;
	LastReport = FString::Printf(TEXT("map=%d(%s) npcs=%d spawners=%d enemies=%d skippedNpcNoShop=%d skippedNpc=%d skippedMonster=%d skippedInvasion=%d actors=%d | %s"),
		MapNumber, *MapName, CountNpcs, CountSpawners, CountEnemies, SkipNoShop, SkipNpc, SkipMon, SkipInv, SpawnedActors.Num(), *Details.Left(900));
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalSpawn]: %s"), *LastReport);
	return CountSpawners;
}

int32 UAoaOriginalSpawnDirector::SpawnSpellMentorInternal(int32 MapNumber)
{
	UWorld* World = GetWorld();
	if (!World) { return 0; }
	const TSharedPtr<FJsonObject> Root = ReadRuntime();
	if (!Root.IsValid()) { return 0; }
	const TSharedPtr<FJsonValue> SV = Root->TryGetField(TEXT("spell_shop"));
	const TSharedPtr<FJsonObject> SS = (SV.IsValid() && SV->Type == EJson::Object) ? SV->AsObject() : nullptr;
	if (!RtBool(SS, TEXT("enabled"), true)) { return 0; }
	const int32 CfgMap = FMath::RoundToInt(RtNum(SS, TEXT("map"), 0));
	if (CfgMap != MapNumber) { return 0; }
	const int32 MuX = FMath::RoundToInt(RtNum(SS, TEXT("mu_x"), 133));
	const int32 MuY = FMath::RoundToInt(RtNum(SS, TEXT("mu_y"), 135));
	const int32 Dir = FMath::RoundToInt(RtNum(SS, TEXT("dir"), 2));
	const int32 Price = FMath::RoundToInt(RtNum(SS, TEXT("tome_price"), 1));
	const int32 Stock = FMath::RoundToInt(RtNum(SS, TEXT("stock"), 99));
	FString NpcName = TEXT("Arquimago Solon");
	if (SS.IsValid())
	{
		const TSharedPtr<FJsonValue> NV = SS->TryGetField(TEXT("npc_name"));
		if (NV.IsValid() && NV->Type == EJson::String && !NV->AsString().IsEmpty()) { NpcName = NV->AsString(); }
	}
	FVector Loc;
	if (!UAoaOriginalMapLibrary::MuTileToWorld(MapNumber, MuX, MuY, Loc)) { return 0; }
	for (TActorIterator<AAoaMerchantActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("AoaSpellMentor")) && FVector::DistSquared(It->GetActorLocation(), Loc) < FMath::Square(200.f)) { return 0; }
	}
	Loc.Z = ResolveGroundZ(Loc, nullptr);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AAoaMerchantActor* Npc = World->SpawnActor<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Loc, FRotator(0.f, static_cast<float>(Dir * 45), 0.f), SP);
	if (!Npc) { return 0; }
	Npc->Tags.AddUnique(TEXT("AoaOrigSpawn"));
	Npc->Tags.AddUnique(TEXT("AoaSpellMentor"));
	if (!Npc->ConfigureAsSpellMentor(NpcName, Price, Stock)) { Npc->Destroy(); return 0; }
	SpawnedActors.Add(Npc);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalSpawn]: SPELL_MENTOR '%s' @mu(%d,%d)->(%.0f,%.0f,%.0f) tomos=%d price=%d stock=%d"),
		*NpcName, MuX, MuY, Loc.X, Loc.Y, Loc.Z, Npc->GetMerchant() ? Npc->GetMerchant()->Stock.Num() : -1, Price, Stock);
	return 1;
}

int32 UAoaOriginalSpawnDirector::SpawnSpellMentor(int32 MapNumber)
{
	return SpawnSpellMentorInternal(MapNumber);
}

int32 UAoaOriginalSpawnDirector::ClearOriginalSpawns()
{
	UWorld* World = GetWorld();
	int32 Removed = 0;
	if (World)
	{
		TArray<AActor*> ToDestroy;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("AoaOrigSpawn"))) { ToDestroy.Add(*It); }
		}
		for (AActor* A : ToDestroy)
		{
			if (IsValid(A)) { A->Destroy(); ++Removed; }
		}
		// spawners podem ter inimigos filhos sem a tag; garante limpeza dos spawners rastreados
		for (AActor* A : SpawnedActors)
		{
			if (IsValid(A)) { A->Destroy(); }
		}
	}
	SpawnedActors.Reset();
	LastSpawnedNpc = 0; LastSpawnedSpawners = 0; LastSpawnedEnemies = 0; LastSkippedNpcs = 0; LastSkippedMonsters = 0; LastSpawnedTalkNpcs = 0;
	LastReport = FString::Printf(TEXT("limpo (%d atores removidos)"), Removed);
	return Removed;
}
