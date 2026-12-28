#include "SumoTuningPanel.h"

#if !UE_BUILD_SHIPPING

#include "HAL/PlatformApplicationMisc.h"
#include "Styling/CoreStyle.h"
#include "SumoTuning.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
FText ToShown(const std::string& Text)
{
	return FText::FromString(FString(UTF8_TO_TCHAR(Text.c_str())));
}

FSlateFontInfo Font(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}
}

void SSumoTuningPanel::Construct(const FArguments& Args, FSumoTuning* InTuning)
{
	Tuning = InTuning;
	OnChanged = Args._OnChanged;

	ChildSlot
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Fill)
	[
		SNew(SBox)
		.WidthOverride(470.0f)
		.Padding(FMargin(0.0f, 70.0f, 12.0f, 12.0f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.01f, 0.01f, 0.015f, 0.85f))
			.Padding(12.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(Font(14, true))
					.Text_Lambda([this]() { return FText::FromString(TEXT("Preset: ") + Tuning->GetPresetName()); })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeButton(TEXT("Next preset"), TEXT("Also F2, or View on a controller"),
							[this]() { Tuning->NextPreset(); Message.Reset(); })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeButton(TEXT("Undo"), TEXT("Back to the preset as it was"),
							[this]() { Tuning->Undo(); Message.Reset(); })
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeButton(TEXT("Save"), TEXT("Keep these values as a preset of your own"), [this]()
						{
							const FString Name = Tuning->SavePreset();
							Message = Name.IsEmpty() ? FString(TEXT("Couldn't write the file"))
								: FString::Printf(TEXT("Saved as Tuning/presets/%s.json"), *Name);
						})
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakeButton(TEXT("Copy"), TEXT("Copy what you changed, as text"), [this]()
						{
							FPlatformApplicationMisc::ClipboardCopy(*Tuning->DescribeChanges());
							Message = TEXT("Copied");
						})
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Font(Font(10))
					.Text_Lambda([this]() { return FText::FromString(Message); })
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						SAssignNew(Rows, SVerticalBox)
					]
				]
			]
		]
	];
	Fill();
}

void SSumoTuningPanel::Tick(const FGeometry& Geometry, const double Time, const float Seconds)
{
	SCompoundWidget::Tick(Geometry, Time, Seconds);
	if (ShownEntries != static_cast<int32>(Tuning->GetEntries().size()))
	{
		Fill();
	}
}

void SSumoTuningPanel::Fill()
{
	Rows->ClearChildren();
	const std::vector<sumo::TuningEntry>& Entries = Tuning->GetEntries();
	ShownEntries = static_cast<int32>(Entries.size());
	std::string Group;
	for (int32 Index = 0; Index < ShownEntries; ++Index)
	{
		if (Entries[Index].group != Group)
		{
			Group = Entries[Index].group;
			Rows->AddSlot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 4.0f)
			[
				SNew(STextBlock).Font(Font(12, true)).Text(ToShown(Group))
			];
		}
		Rows->AddSlot().AutoHeight().Padding(0.0f, 1.0f)
		[
			MakeRow(Index)
		];
	}
}

TSharedRef<SWidget> SSumoTuningPanel::MakeRow(int32 Entry)
{
	const sumo::TuningEntry& One = Tuning->GetEntries()[Entry];
	const FString Name = FString(UTF8_TO_TCHAR(One.name.c_str())).Replace(TEXT("_"), TEXT(" "));
	const auto Color = [this, Entry]()
	{
		return FSlateColor(Tuning->IsChanged(Entry) ? FLinearColor(1.0f, 0.75f, 0.25f) : FLinearColor::White);
	};
	return SNew(SHorizontalBox)
		.ToolTipText(FText::FromString(FString::Printf(TEXT("%s (%s)"), UTF8_TO_TCHAR(One.note.c_str()),
			UTF8_TO_TCHAR(One.unit.c_str()))))
		+ SHorizontalBox::Slot().FillWidth(0.34f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Font(Font(10)).Text(FText::FromString(Name)).ColorAndOpacity_Lambda(Color)
		]
		+ SHorizontalBox::Slot().FillWidth(0.5f).VAlign(VAlign_Center)
		[
			SNew(SSlider)
			.IsFocusable(false)
			.Value_Lambda([this, Entry]() { return static_cast<float>(Tuning->GetShare(Entry)); })
			.OnValueChanged_Lambda([this, Entry](float Share)
			{
				Tuning->SetShare(Entry, Share);
				OnChanged.ExecuteIfBound();
			})
		]
		+ SHorizontalBox::Slot().FillWidth(0.16f).VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Font(Font(10))
			.ColorAndOpacity_Lambda(Color)
			.Text_Lambda([this, Entry]()
			{
				const std::vector<sumo::TuningEntry>& Now = Tuning->GetEntries();
				return Entry < static_cast<int32>(Now.size()) ? ToShown(sumo::FormatDecimal(Now[Entry].value)) : FText();
			})
		];
}

TSharedRef<SWidget> SSumoTuningPanel::MakeButton(const FString& Label, const FString& Help, TFunction<void()> Press)
{
	return SNew(SButton)
		.IsFocusable(false)
		.ToolTipText(FText::FromString(Help))
		.OnClicked_Lambda([this, Do = MoveTemp(Press)]()
		{
			Do();
			OnChanged.ExecuteIfBound();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Font(Font(11)).Text(FText::FromString(Label))
		];
}

#endif
