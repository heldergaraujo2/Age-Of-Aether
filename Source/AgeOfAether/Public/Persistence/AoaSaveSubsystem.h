#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaSaveSubsystem.generated.h"

class AAoaCharacter;

/** U12 - Persistencia local (1o ciclo): save/load JSON proprio, versionado, atomico e validado.
 *  Sem SQL/rede legado; arquivo local em Saved/AoaSaves/<slot>.json. */

UENUM(BlueprintType)
enum class EAoaSaveCode : uint8
{
	Ok,
	InvalidSlot,
	WriteFailed,
	NotFound,
	ReadFailed,
	ParseError,
	UnsupportedVersion,
	InvalidData,
	ApplyFailed,
	DeleteFailed
};

USTRUCT(BlueprintType)
struct FAoaSaveResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	EAoaSaveCode Code = EAoaSaveCode::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	FString Slot;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	FString FilePath;

	UPROPERTY(BlueprintReadOnly, Category = "Save")
	int32 Bytes = 0;

	static FAoaSaveResult MakeOk(const FString& InDetail) { FAoaSaveResult R; R.bSuccess = true; R.Code = EAoaSaveCode::Ok; R.Detail = InDetail; return R; }
	static FAoaSaveResult MakeError(EAoaSaveCode InCode, const FString& InDetail) { FAoaSaveResult R; R.bSuccess = false; R.Code = InCode; R.Detail = InDetail; return R; }
};

UCLASS()
class UAoaSaveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentSchemaVersion = 2;

	/** Diretorio alternativo para testes (vazio = Saved/AoaSaves). */
	void SetSaveDirectoryOverride(const FString& InDir) { DirectoryOverride = InDir; }
	void ClearSaveDirectoryOverride() { DirectoryOverride.Empty(); }
	FString GetSaveDirectory() const;
	FString GetSlotPath(const FString& Slot) const;
	bool IsValidSlot(const FString& Slot) const;
	bool DoesSaveExist(const FString& Slot) const;
	FAoaSaveResult DeleteSave(const FString& Slot);

	UFUNCTION(BlueprintCallable, Category = "Save")
	FAoaSaveResult SaveCharacter(AAoaCharacter* Player, const FString& Slot);

	UFUNCTION(BlueprintCallable, Category = "Save")
	FAoaSaveResult LoadCharacter(AAoaCharacter* Player, const FString& Slot);

protected:
	FString DirectoryOverride;
};
