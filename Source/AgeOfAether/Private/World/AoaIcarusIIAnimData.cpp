#include "World/AoaIcarusIIAnimData.h"
#include "Misc/FileHelper.h"

bool UAoaIcarusIIAnimData::LoadPayloadFromFile(const FString& FilePath)
{
	TArray<uint8> Loaded;
	if (!FFileHelper::LoadFileToArray(Loaded, *FilePath))
	{
		UE_LOG(LogTemp, Error, TEXT("AoaIcarusIIAnimData: falha ao ler %s"), *FilePath);
		return false;
	}
	Payload = MoveTemp(Loaded);
	PayloadBytes = Payload.Num();
	Modify();
	MarkPackageDirty();
	UE_LOG(LogTemp, Display, TEXT("AoaIcarusIIAnimData: payload carregado (%d bytes) de %s"), PayloadBytes, *FilePath);
	return PayloadBytes > 0;
}
