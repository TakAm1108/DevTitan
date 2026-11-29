/****************************************************************************
 *
 * CRI Middleware SDK
 *
 * Copyright (c) 2021 CRI Middleware Co., Ltd.
 *
 * Library  : CRIWARE plugin for Unreal Engine
 * Module   : CriWareCoreEditor
 * File     : AtomRackDetails.cpp
 *
 ****************************************************************************/

#include "AtomRackDetails.h"

#include "DetailLayoutBuilder.h"
#include "DetailCategoryBuilder.h"
#include "DetailWidgetRow.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Text/STextBlock.h"

#include "Atom/AtomRack.h"
#include "Atom/AtomConfig.h"

#include "Customizations/SubObjectPicker.h"

#define LOCTEXT_NAMESPACE	"AtomRackDetailsInspector"

TSharedRef<IDetailCustomization> FAtomRackDetails::MakeInstance()
{
	return MakeShareable(new FAtomRackDetails);
}

void FAtomRackDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	// Obtain object on customization
	/*TArray<TWeakObjectPtr<UObject>> Objects;
	DetailLayout.GetObjectsBeingCustomized(Objects);
	if (Objects.Num() != 1)
	{
		return;
	}
	CachedRack = CastChecked<UAtomRack>(Objects[0].Get());*/

	// Set Atom Rack category in first position.
	IDetailCategoryBuilder& CategoryBuilder = DetailLayout.EditCategory(TEXT("Atom Rack"), LOCTEXT("AtomRackMixerDisplayName", "Atom Rack"));
	
	// Hide Mute properties - not available yet
	auto MuteHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, bMuteWhenBackgrounded));
	MuteHandle->MarkHiddenByCustomization();

	// Set AtomConfig property.
	AtomConfigHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, AtomConfig));
	AtomConfigHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FAtomRackDetails::OnAtomConfigChanged));
	CategoryBuilder.AddProperty(AtomConfigHandle);

	// Set DspBusSetting property
	DspBusSettingHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, DspBusSetting));
	DspBusSettingHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FAtomRackDetails::OnDspBusSettingChanged));
	
	// replace picker customization because we want to share the AtomConfig handle both Mixer settings and snapshots
	// Configure filter for asset picker.
	FSubObjectPickerConfig Config;
	Config.ParentHandle = AtomConfigHandle;
	Config.ObjectHandle = DspBusSettingHandle;
	Config.OnGetSubObjects = FOnGetSubObjectAssets::CreateLambda([this](TSharedPtr<IPropertyHandle>, TArray<FAssetData>& Assets)
	{
		UObject* ConfigObject = nullptr;
		AtomConfigHandle->GetValue(ConfigObject);
		if (UAtomConfig* AtomConfig = Cast<UAtomConfig>(ConfigObject))
		{
			for (int Index = 0; Index < AtomConfig->GetNumDspBusSettings(); Index++)
			{
				Assets.Add(AtomConfig->GetDspBusSetting(Index));
			}
		}
	});
	Config.bOpenAssetOnDoubleClick = true;
	Config.bAllowAssetDragging = true;
	Config.bAllowAssetDropping = true;

	DspBusSettingPicker = MakeShared<FSubObjectPicker>(Config);

	IDetailPropertyRow& BusRow = CategoryBuilder.AddProperty(DspBusSettingHandle.ToSharedRef());
	BusRow.CustomWidget()
		.NameContent()
		[
			DspBusSettingPicker->CreateSubObjectPropertyNameWidget()
		]
		.ValueContent()
		[
			DspBusSettingPicker->CreateSubObjectPropertyValueWidget()
		];

	// Set DspBusSettingName next (read only)
	DspBusSettingNameHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, DspBusSettingName));
	IDetailPropertyRow& DspBusSettingNameRow = CategoryBuilder.AddProperty(DspBusSettingNameHandle);

	// Customize Snapshot with a combo-box
	SnapshotHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, SnapshotName));
	IDetailPropertyRow& SnapshotRow = CategoryBuilder.AddProperty(SnapshotHandle);

	// Drop box names
	TSharedPtr<FString> InitialSelectedSnapshotName = GenerateCachedSnapshotNames();

	// Snapshot customization
	SnapshotRow.CustomWidget()
		.NameContent()
		[
			SnapshotHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		[
			SAssignNew(SnapshotComboBox, SComboBox<TSharedPtr<FString>>)
			.OptionsSource(&CachedSnapshotNameArray)
			.IsEnabled(this, &FAtomRackDetails::IsSnapshotComboBoxEnabled)
			.OnGenerateWidget(this, &FAtomRackDetails::OnGenerateSnapshotComboBoxWidget)
			.OnComboBoxOpening(this, &FAtomRackDetails::OnSnapshotComboBoxOpening)
			.OnSelectionChanged(this, &FAtomRackDetails::OnSnapshotComboBoxSelectionChanged)
			.InitiallySelectedItem(InitialSelectedSnapshotName)
			.ContentPadding(FMargin(2.0f, 2.0f))
			.Content()
			[
				SNew(STextBlock)
				.Text(this, &FAtomRackDetails::GetSnapshotComboBoxContent)
				.Font(IDetailLayoutBuilder::GetDetailFont())
				.ToolTipText(this, &FAtomRackDetails::GetSnapshotComboBoxToolTip)
			]
		];

	// Set Rack hierarchy properties.
	auto ParentRackHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, ParentRack), UAtomRackWithParentBase::StaticClass());
	CategoryBuilder.AddProperty(ParentRackHandle);
	auto ChildRacksHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, ChildRacks), UAtomRackBase::StaticClass());
	CategoryBuilder.AddProperty(ChildRacksHandle);

	// Set buses collpased by default.
	auto BusesHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, Buses));
	CategoryBuilder.AddProperty(BusesHandle).ShouldAutoExpand(false);

	// Set Sound Renderer category.
	DetailLayout.EditCategory(TEXT("Sound Renderer"), LOCTEXT("SoundRendererMixerDisplayName", "Sound Renderer"));

	// Get the master bus.
	TSharedPtr<IPropertyHandle> MasterBusHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomRack, MasterBus), UAtomRackWithParentBase::StaticClass());

	// Hide Bus Information category of master bus.
	DetailLayout.HideCategory(TEXT("Atom Bus"));

	// Rename Envelope Follower category of master bus.
	DetailLayout.EditCategory(TEXT("Envelope Follower"), LOCTEXT("MasterBusEnvelopeFollowerDisplayName", "Envelope Follower (Master Bus)"));

	// Rename Level Mixer category of master bus.
	DetailLayout.EditCategory(TEXT("Level Mixer"), LOCTEXT("MasterBusLevelMixerDisplayName", "Level Mixer (Master Bus)"));

	// Hide Mixer Output category of master bus.
	DetailLayout.HideCategory(TEXT("Mixer Output"));

	// Hide Effects category of master bus.
	DetailLayout.HideCategory(TEXT("Effects"));

	// Show only Effects category if master bus uses effects.
	UObject* BusObject = nullptr;
	MasterBusHandle->GetValue(BusObject);
	if (UAtomBus* MasterBus = Cast<UAtomBus>(BusObject))
	{
		if (MasterBus->GetNumEffectPresets() > 0)
		{
			auto ListEffectSource = TArray<FName>();
			for (int Index = 0; Index < MasterBus->GetNumEffectPresets(); ++Index)
			{
				ListEffectSource.Add(MasterBus->GetEffectPreset(Index)->GetEffectName());
			}

			IDetailCategoryBuilder& MasterBusCategoryBuilder = DetailLayout.EditCategory(TEXT("Effects (Master Bus)"));
			MasterBusCategoryBuilder.AddCustomRow(LOCTEXT("ListMasterBusEffectsDisplayName", "Effect List"))
				.NameContent()
				[
					SNew(STextBlock)
					.Text(LOCTEXT("ListMasterBusEffectsDisplayName", "Effect List"))
					.Font(IDetailLayoutBuilder::GetDetailFont())
				]
				.ValueContent()
				[
					SNew(SBox)
					.MinDesiredHeight(100.0f)
					[
						SNew(SListView<FName>)
						.ListItemsSource(&ListEffectSource)
						.OnGenerateRow_Lambda([](FName Item, const TSharedRef<STableViewBase>& OwnerTable)
						{
							return SNew(STableRow<FName>, OwnerTable)
								[
									SNew(STextBlock).Text(FText::FromName(Item))
								];
						})
						.HeaderRow
						(
							SNew(SHeaderRow)
							+ SHeaderRow::Column("EffectName").DefaultLabel(LOCTEXT("MasterBusEffectPresetNameColumnDisplayName", "Effect Preset Name"))
						)
					]
				];
		}
	}
}

void FAtomRackDetails::OnAtomConfigChanged()
{
	OnDspBusSettingChanged();
}

void FAtomRackDetails::OnDspBusSettingChanged()
{
	if (SnapshotComboBox)
	{
		TSharedPtr<FString> SelectedName = GenerateCachedSnapshotNames();
		SnapshotComboBox->SetSelectedItem(SelectedName);
		SnapshotComboBox->RefreshOptions();
	}
}

TSharedPtr<FString> FAtomRackDetails::GenerateCachedSnapshotNames()
{
	TSharedPtr<FString> InitialSelectedSnapshot = MakeShared<FString>(TEXT("None"));
	CachedSnapshotNameArray.Reset();
	CachedSnapshotNameArray.Add(InitialSelectedSnapshot);

	UObject* DspBusSettingObject = nullptr;
	DspBusSettingHandle->GetValue(DspBusSettingObject);
	if (UAtomDspBusSetting* DspBusSetting = Cast<UAtomDspBusSetting>(DspBusSettingObject))
	{
		FString RackSnapshot;
		SnapshotHandle->GetValue(RackSnapshot);

		for (int Index = 0; DspBusSetting && Index < DspBusSetting->GetNumSnapshots(); ++Index)
		{
			TSharedPtr<FString> SnapshotName = MakeShared<FString>(DspBusSetting->GetSnapshotName(Index));
			CachedSnapshotNameArray.Add(SnapshotName);

			if (!RackSnapshot.IsEmpty() && RackSnapshot == *SnapshotName)
			{
				InitialSelectedSnapshot = SnapshotName;
			}
		}
	}

	return InitialSelectedSnapshot;
}

bool FAtomRackDetails::IsSnapshotComboBoxEnabled() const
{
	UObject* DspBusSetting = nullptr;
	DspBusSettingHandle->GetValue(DspBusSetting);
	return DspBusSetting != nullptr;
}

TSharedRef<SWidget> FAtomRackDetails::OnGenerateSnapshotComboBoxWidget(TSharedPtr<FString> StringItem)
{
	return SNew(STextBlock)
		.Text(FText::FromString(*StringItem))
		.Font(IDetailLayoutBuilder::GetDetailFont());
}

void FAtomRackDetails::OnSnapshotComboBoxOpening()
{
	TSharedPtr<FString> SelectedName = GenerateCachedSnapshotNames();
	SnapshotComboBox->SetSelectedItem(SelectedName);
	SnapshotComboBox->RefreshOptions();
}

void FAtomRackDetails::OnSnapshotComboBoxSelectionChanged(TSharedPtr<FString> NameItem, ESelectInfo::Type SelectInfo)
{
	if (NameItem.IsValid())
	{
		SnapshotHandle->SetValue(*NameItem != TEXT("None") ? *NameItem : FString());
	}
}

FText FAtomRackDetails::GetSnapshotComboBoxContent() const
{
	FString SnapshotName;
	SnapshotHandle->GetValue(SnapshotName);
	return FText::FromString(!SnapshotName.IsEmpty() ? SnapshotName : TEXT("None"));
}

FText FAtomRackDetails::GetSnapshotComboBoxToolTip() const
{
	FString SnapshotName;
	SnapshotHandle->GetValue(SnapshotName);
	return FText::FromString(!SnapshotName.IsEmpty() ? SnapshotName : TEXT("None"));
}

TSharedRef<IDetailCustomization> FAtomSoundfieldRackDetails::MakeInstance()
{
	return MakeShareable(new FAtomSoundfieldRackDetails);
}

void FAtomSoundfieldRackDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	// Set Atom Rack category in first position.
	DetailLayout.EditCategory(TEXT("Atom Rack"), LOCTEXT("AtomRackMixerDisplayName", "Atom Rack"));

	// Set Sound Renderer category.
	DetailLayout.EditCategory(TEXT("Sound Renderer"), LOCTEXT("SoundRendererMixerDisplayName", "Sound Renderer"));

	// Get the master bus.
	MasterBusHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomSoundfieldRack, MasterBus), UAtomRackWithParentBase::StaticClass());

	// Hide Bus Information category of master bus.
	DetailLayout.HideCategory(TEXT("Atom Bus"));
	
	// Rename Level Mixer category of master bus and edit behavior.
	IDetailCategoryBuilder& LevelMixerCategory = DetailLayout.EditCategory(TEXT("Level Mixer"), LOCTEXT("MasterBusLevelMixerDisplayName", "Level Mixer (Master Bus)"));

	// Hide bus sends.
	TSharedPtr<IPropertyHandle> SendsHandle = MasterBusHandle->GetChildHandle(TEXT("Sends"));
	SendsHandle->MarkHiddenByCustomization();

	// Get the renderer type.
	RendererTypeHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomSoundfieldRack, SoundfieldRendererType));
	RendererTypeHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FAtomSoundfieldRackDetails::OnSoundfieldRendererTypeChanged));

	// Get the source mixer's spatialization type.
	TSharedPtr<IPropertyHandle> SpatializationHandle = MasterBusHandle->GetChildHandle(TEXT("SpatializationType"));
	LevelMixerCategory.AddProperty(SpatializationHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Set the mixer panning.
	TSharedPtr<IPropertyHandle> PanningHandle = MasterBusHandle->GetChildHandle(TEXT("Panning"));
	LevelMixerCategory.AddProperty(PanningHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Set the mixer level matrix.
	TSharedPtr<IPropertyHandle> MatrixHandle = MasterBusHandle->GetChildHandle(TEXT("ChannelLevelMatrix"));
	LevelMixerCategory.AddProperty(MatrixHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Set the Wet level.
	TSharedPtr<IPropertyHandle> WetLevelModulationHandle = MasterBusHandle->GetChildHandle(TEXT("WetLevelModulation"));
	LevelMixerCategory.AddProperty(WetLevelModulationHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Set the Dry level.
	TSharedPtr<IPropertyHandle> DryLevelModulationHandle = MasterBusHandle->GetChildHandle(TEXT("DryLevelModulation"));
	LevelMixerCategory.AddProperty(DryLevelModulationHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Rename Envelope Follower category of master bus and edit behavior.
	IDetailCategoryBuilder& EnvelopeFollowerCategory = DetailLayout.EditCategory(TEXT("Envelope Follower"), LOCTEXT("MasterBusEnvelopeFollowerDisplayName", "Envelope Follower (Master Bus)"));
	
	// Set the Attack Time.
	TSharedPtr<IPropertyHandle> EnvelopeFollowerAttackTimeHandle = MasterBusHandle->GetChildHandle(TEXT("EnvelopeFollowerAttackTime"));
	EnvelopeFollowerCategory.AddProperty(EnvelopeFollowerAttackTimeHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));
	
	// Set the realse Time
	TSharedPtr<IPropertyHandle> EnvelopeFollowerReleaseTimeHandle = MasterBusHandle->GetChildHandle(TEXT("EnvelopeFollowerReleaseTime"));
	EnvelopeFollowerCategory.AddProperty(EnvelopeFollowerReleaseTimeHandle.ToSharedRef())
		.Visibility(TAttribute<EVisibility>(this, &FAtomSoundfieldRackDetails::IsSpatializationVisible));

	// Hide Mixer Output category of master bus.
	DetailLayout.HideCategory(TEXT("Mixer Output"));

	// Show only Effects category if master bus uses effects.
	UObject* BusObject = nullptr;
	MasterBusHandle->GetValue(BusObject);
	if (UAtomBus* MasterBus = Cast<UAtomBus>(BusObject))
	{
		if (MasterBus->GetNumEffectPresets() > 0)
		{
			DetailLayout.EditCategory(TEXT("Effects"), LOCTEXT("MasterBusEffectsDisplayName", "Effects (Master Bus)"));
		}
		else
		{
			DetailLayout.HideCategory(TEXT("Effects"));
		}
	}
}

EVisibility FAtomSoundfieldRackDetails::IsSpatializationVisible() const
{
	EAtomSoundfieldRendererType Type;
	RendererTypeHandle->GetValue((uint8&)Type);

	if (Type == EAtomSoundfieldRendererType::Ambisonics || Type == EAtomSoundfieldRendererType::SoundObject)
	{
		return EVisibility::Hidden;
	}

	return EVisibility::Visible;
}

void FAtomSoundfieldRackDetails::OnSoundfieldRendererTypeChanged()
{
	EAtomSoundfieldRendererType Type;
	RendererTypeHandle->GetValue((uint8&)Type);

	if (Type == EAtomSoundfieldRendererType::Ambisonics || Type == EAtomSoundfieldRendererType::SoundObject)
	{
		UObject* BusObject = nullptr;
		MasterBusHandle->GetValue(BusObject);
		if (UAtomBus* MasterBus = Cast<UAtomBus>(BusObject))
		{
			MasterBus->SpatializationType = EAtomSpatializationType::SendToChannel;
		}
	}
}

TSharedRef<IDetailCustomization> FAtomEndpointRackDetails::MakeInstance()
{
	return MakeShareable(new FAtomEndpointRackDetails);
}

void FAtomEndpointRackDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{

}

TSharedRef<IDetailCustomization> FAtomSoundfieldEndpointRackDetails::MakeInstance()
{
	return MakeShareable(new FAtomSoundfieldEndpointRackDetails);
}

void FAtomSoundfieldEndpointRackDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{

}

#undef LOCTEXT_NAMESPACE
