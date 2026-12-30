#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

// Modulo runtime principal do projeto original Age of AetheR (MISSAO_01_REV02).
class FAgeOfAetherModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
