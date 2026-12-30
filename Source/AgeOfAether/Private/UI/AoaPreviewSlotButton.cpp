#include "UI/AoaPreviewSlotButton.h"

void UAoaPreviewSlotButton::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	OnHovered.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleHovered);
	OnUnhovered.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleUnhovered);
	OnClicked.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleClicked);
}

TSharedRef<SWidget> UAoaPreviewSlotButton::RebuildWidget()
{
	OnHovered.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleHovered);
	OnUnhovered.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleUnhovered);
	OnClicked.AddUniqueDynamic(this, &UAoaPreviewSlotButton::HandleClicked);
	return Super::RebuildWidget();
}

void UAoaPreviewSlotButton::HandleHovered()
{
	OnPreviewHovered.ExecuteIfBound();
}

void UAoaPreviewSlotButton::HandleUnhovered()
{
	OnPreviewUnhovered.ExecuteIfBound();
}

void UAoaPreviewSlotButton::HandleClicked()
{
	OnPreviewClicked.ExecuteIfBound();
}
