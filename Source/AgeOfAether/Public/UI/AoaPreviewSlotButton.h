#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Widgets/SWidget.h"
#include "AoaPreviewSlotButton.generated.h"

/** Botao transparente com callbacks C++ de hover/unhover/click para slots de itens em qualquer janela. */
UCLASS()
class UAoaPreviewSlotButton : public UButton
{
	GENERATED_BODY()

public:
	FSimpleDelegate OnPreviewHovered;
	FSimpleDelegate OnPreviewUnhovered;
	FSimpleDelegate OnPreviewClicked;

protected:
	virtual void SynchronizeProperties() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UFUNCTION()
	void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	UFUNCTION()
	void HandleClicked();
};
