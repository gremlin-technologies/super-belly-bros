#pragma once

#include "CoreMinimal.h"

// Shipping builds leave the panel out.
#if !UE_BUILD_SHIPPING

#include "Widgets/SCompoundWidget.h"

class FSumoTuning;
class SVerticalBox;

// A slider for every value in the tuning files, in the files' groups. It is built from the
// files, so a new value shows up by itself. Nothing in it takes the keyboard, so both players
// can go on playing.
class SSumoTuningPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSumoTuningPanel) {}
	// Called after any change.
	SLATE_EVENT(FSimpleDelegate, OnChanged)
	SLATE_END_ARGS()

	// Tuning has to outlive the panel.
	void Construct(const FArguments& Args, FSumoTuning* InTuning);

	virtual bool SupportsKeyboardFocus() const override { return false; }
	virtual void Tick(const FGeometry& Geometry, const double Time, const float Seconds) override;

private:
	void Fill();
	TSharedRef<SWidget> MakeRow(int32 Entry);
	TSharedRef<SWidget> MakeButton(const FString& Label, const FString& Help, TFunction<void()> Press);

	FSumoTuning* Tuning = nullptr;
	FSimpleDelegate OnChanged;
	TSharedPtr<SVerticalBox> Rows;
	int32 ShownEntries = 0;
	FString Message;
};

#endif
