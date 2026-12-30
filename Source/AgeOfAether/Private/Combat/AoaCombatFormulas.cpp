#include "Combat/AoaCombatFormulas.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace AoaCombatFormulas
{
	FAoaAttrSet Combine(const FAoaAttrSet& Base, const FAoaAttrMods& Mods)
	{
		FAoaAttrSet Out;
		Out.MaxHP = FMath::Max(1, Base.MaxHP + Mods.MaxHP);
		Out.MaxMana = FMath::Max(0, Base.MaxMana + Mods.MaxMana);
		Out.Attack = FMath::Max(0, Base.Attack + Mods.Attack);
		Out.Defense = FMath::Max(0, Base.Defense + Mods.Defense);
		return Out;
	}

	int32 ComputeRawDamage(int32 AttackPower, float Multiplier)
	{
		if (AttackPower <= 0 || Multiplier <= 0.f) { return 0; }
		const double Value = static_cast<double>(AttackPower) * static_cast<double>(Multiplier);
		if (Value >= static_cast<double>(TNumericLimits<int32>::Max())) { return TNumericLimits<int32>::Max(); }
		return FMath::Max(0, FMath::RoundToInt(Value));
	}

	int32 ComputeFinalDamage(int32 RawDamage, int32 Defense, int32 DefenseConstantK, int32 MinDamage)
	{
		if (RawDamage <= 0) { return 0; }
		const int32 SafeK = FMath::Max(1, DefenseConstantK);
		const int32 SafeDef = FMath::Max(0, Defense);
		const int32 SafeMin = FMath::Clamp(MinDamage, 1, RawDamage);
		const double Value = static_cast<double>(RawDamage) * static_cast<double>(SafeK) / static_cast<double>(SafeK + SafeDef);
		if (Value >= static_cast<double>(TNumericLimits<int32>::Max())) { return TNumericLimits<int32>::Max(); }
		return FMath::Clamp(FMath::RoundToInt(Value), SafeMin, RawDamage);
	}
}

const FName FAoaSkillRegistry::BasicAttackId(TEXT("basic"));
const FName FAoaSkillRegistry::ArdosianStrikeId(TEXT("aoa.golpe.ardosiano"));

namespace
{
	int32 AoaSkInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return FMath::RoundToInt(V->AsNumber()); }
		if (V->Type == EJson::String) { return FCString::Atoi(*V->AsString()); }
		return Def;
	}

	double AoaSkNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def = 0.0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	int32 AoaSkillOriginalLoaded = -1;

	void AoaBuildBuiltinSkills(TArray<FAoaSkillDef>& D)
	{
		FAoaSkillDef Basic;
		Basic.SkillId = FAoaSkillRegistry::BasicAttackId;
		Basic.DisplayName = NSLOCTEXT("AoaSkills", "Basic", "Golpe Basico");
		Basic.ManaCost = 0;
		Basic.CooldownSeconds = 0.6;
		Basic.DamageMultiplier = 1.0f;
		Basic.RangeCm = 250.f;
		Basic.bBasicAttack = true;
		Basic.ClassMask = 0x7F; // todas as classes
		D.Add(Basic);

		FAoaSkillDef Strike;
		Strike.SkillId = FAoaSkillRegistry::ArdosianStrikeId;
		Strike.DisplayName = NSLOCTEXT("AoaSkills", "ArdosianStrike", "Golpe Ardosiano");
		Strike.ManaCost = 15;
		Strike.CooldownSeconds = 3.0;
		Strike.DamageMultiplier = 2.0f;
		Strike.RangeCm = 300.f;
		Strike.bBasicAttack = false;
		Strike.ClassMask = 0x7F; // todas as classes
		D.Add(Strike);
	}

	void AoaAppendOriginalSkills(TArray<FAoaSkillDef>& D)
	{
		AoaSkillOriginalLoaded = 0;
		FString Text;
		const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("skills.json"));
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return; }
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
		const TSharedPtr<FJsonValue> SkillsV = Root->TryGetField(TEXT("skills"));
		if (!SkillsV.IsValid() || SkillsV->Type != EJson::Array) { return; }
		for (const TSharedPtr<FJsonValue>& SV : SkillsV->AsArray())
		{
			const TSharedPtr<FJsonObject> R = (SV.IsValid() && SV->Type == EJson::Object) ? SV->AsObject() : nullptr;
			if (!R.IsValid()) { continue; }
			const int32 Id = AoaSkInt(R, TEXT("id"));
			const TSharedPtr<FJsonValue> NameV = R->TryGetField(TEXT("name"));
			const FString Name = (NameV.IsValid() && NameV->Type == EJson::String) ? NameV->AsString() : FString::Printf(TEXT("Skill %d"), Id);
			const double Dmg = AoaSkNum(R, TEXT("damage"), 0.0);
			const int32 Mp = AoaSkInt(R, TEXT("mp"), 0);
			const double Range = AoaSkNum(R, TEXT("range"), 0.0);
			const double Radio = AoaSkNum(R, TEXT("radio"), 0.0);
			const double Delay = AoaSkNum(R, TEXT("delay"), 0.0);
			FAoaSkillDef S;
			S.SkillId = FAoaSkillRegistry::OriginalSkillId(Id);
			S.DisplayName = FText::FromString(Name);
			S.ManaCost = FMath::Clamp(Mp, 0, 2000);
			S.DamageMultiplier = Dmg > 0.0 ? FMath::RoundToFloat(FMath::Clamp(static_cast<float>(Dmg / 12.0), 0.8f, 12.f) * 100.f) / 100.f : 1.0f;
			float Cd = Dmg > 0.0 ? FMath::Clamp(static_cast<float>(0.6 + Dmg / 40.0), 0.8f, 8.f) : 1.0f;
			if (Delay > 0.0) { Cd = FMath::Clamp(static_cast<float>(Delay / 1000.0), 0.5f, 60.f); }
			S.CooldownSeconds = Cd;
			const double RawRange = Range > 0.0 ? Range : Radio;
			S.RangeCm = RawRange > 0.0 ? FMath::Clamp(static_cast<float>(RawRange * 150.0), 250.f, 1500.f) : 300.f;
			S.bBasicAttack = false;
			S.MuSkillId = Id;
			S.BaseDamage = FMath::RoundToInt(Dmg);
			S.EffectId = AoaSkInt(R, TEXT("effect"), 0);
			S.RequireEnergy = AoaSkInt(R, TEXT("reqEnergy"), 0);
			S.RequireLeadership = AoaSkInt(R, TEXT("reqLeadership"), 0);
			S.SkillType = (R->TryGetField(TEXT("type")).IsValid() && R->TryGetField(TEXT("type"))->Type == EJson::String) ? R->TryGetField(TEXT("type"))->AsString() : FString();
			int32 ReqLvl = AoaSkInt(R, TEXT("reqLevel"), 0);
			int32 Mask = 0;
			static const TCHAR* ClassKeys[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
			const TSharedPtr<FJsonValue> ClassesV = R->TryGetField(TEXT("classes"));
			const TSharedPtr<FJsonObject> ClassesObj = (ClassesV.IsValid() && ClassesV->Type == EJson::Object) ? ClassesV->AsObject() : nullptr;
			if (ClassesObj.IsValid())
			{
				for (int32 c = 0; c < 7; ++c)
				{
					const int32 Val = AoaSkInt(ClassesObj, ClassKeys[c], 0);
					if (Val > 0)
					{
						Mask |= (1 << c);
						// na Skill.txt original a coluna da classe guarda o nivel minimo daquela classe
						ReqLvl = FMath::Max(ReqLvl, Val);
					}
				}
			}
			S.ClassMask = Mask;
			S.RequireLevel = ReqLvl;
			D.Add(S);
			++AoaSkillOriginalLoaded;
		}
	}

	TArray<FAoaSkillDef>& AoaSkillMutable()
	{
		static TArray<FAoaSkillDef> All;
		if (All.Num() == 0)
		{
			AoaBuildBuiltinSkills(All);
			AoaAppendOriginalSkills(All);
		}
		return All;
	}
}

const TArray<FAoaSkillDef>& FAoaSkillRegistry::GetDefaults()
{
	return AoaSkillMutable();
}

void FAoaSkillRegistry::ReloadFromConfig()
{
	TArray<FAoaSkillDef>& All = AoaSkillMutable();
	All.Reset();
	AoaSkillOriginalLoaded = -1;
	AoaBuildBuiltinSkills(All);
	AoaAppendOriginalSkills(All);
}

FName FAoaSkillRegistry::OriginalSkillId(int32 MuSkillId)
{
	return FName(*FString::Printf(TEXT("mu.%d"), MuSkillId));
}

int32 FAoaSkillRegistry::GetOriginalSkillCount()
{
	GetDefaults();
	return AoaSkillOriginalLoaded;
}

const FAoaSkillDef* FAoaSkillRegistry::Find(FName SkillId)
{
	for (const FAoaSkillDef& S : GetDefaults())
	{
		if (S.SkillId == SkillId) { return &S; }
	}
	return nullptr;
}
