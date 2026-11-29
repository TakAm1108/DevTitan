/****************************************************************************
*
* CRI Middleware SDK
*
* Copyright (c) 2021 CRI Middleware Co., Ltd.
*
* Library  : CRIWARE plugin for Unreal Engine 4
* Module   : CriWareWindowsEditor
* File     : CriWareWindowsSettingsDetails.cpp
*
****************************************************************************/

#include "CriWareWindowsSettingsDetails.h"

#include "Misc/PackageName.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Text/STextBlock.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailChildrenBuilder.h"
#include "IDetailPropertyRow.h"
#include "IDetailGroup.h"
#include "DetailCategoryBuilder.h"
#include "PropertyCustomizationHelpers.h"

#include "CriWareWindowsSettings.h"
#include "Atom/AtomWindowsEndpointSettings.h"
#include "CriWare.h"
#include "Customizations/CriWareNameSelector.h"

#if PLATFORM_WINDOWS
#include "Atom/AtomRuntimeWindows.h"
#endif

#define LOCTEXT_NAMESPACE "CriWareWindowsSettingsDetailsInspector"

TSharedRef<IDetailCustomization> FCriWareWindowsSettingsDetails::MakeInstance()
{
	return MakeShareable(new FCriWareWindowsSettingsDetails);
}

void FCriWareWindowsSettingsDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	// Add a group
	IDetailCategoryBuilder& AtomCategory = DetailLayout.EditCategory(TEXT("Atom"));
	IDetailGroup& SoundRendererGroup = AtomCategory.AddGroup("Sound Renderer", LOCTEXT("SoundRendererLabel", "Sound Renderer"));

	// Put existing property from sub-category to group (UE does not support edition of sub-categories).
	TSharedPtr<IPropertyHandle> IDMappingsHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UCriWareWindowsSettings, EndpointMappings));
	check(IDMappingsHandle);
	TSharedPtr<IPropertyHandle> NameMappingsHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UCriWareWindowsSettings, EndpointDisplayNameMappings));
	check(NameMappingsHandle);

	SoundRendererGroup.AddPropertyRow(IDMappingsHandle.ToSharedRef());

	TSharedPtr<IPropertyHandleArray> IDArrayHandle = IDMappingsHandle->AsArray();
	TSharedPtr<IPropertyHandleArray> NameArrayHandle = NameMappingsHandle->AsArray();

	if (IDArrayHandle.IsValid())
	{
		uint32 NumElements = 0;
		IDArrayHandle->GetNumElements(NumElements);
		for (uint32 Index = 0; Index < NumElements; ++Index)
		{
			TSharedPtr<IPropertyHandle> IDHandle = IDArrayHandle->GetElement(Index);
			TSharedPtr<IPropertyHandle> NameHandle;
			if (NameArrayHandle.IsValid())
			{
				NameHandle = NameArrayHandle->GetElement(Index);
			}

			if (IDHandle->IsValidHandle())
			{
				SoundRendererGroup.AddPropertyRow(IDHandle.ToSharedRef())
					.CustomWidget()
					.NameContent()
					[
						IDHandle->CreatePropertyNameWidget()
					]
					.ValueContent()
					[
						SNew(SComboButton)
						.OnGetMenuContent_Lambda([this, IDHandle, NameHandle]() {
							 return MakeAudioDeviceMenu(IDHandle, NameHandle);
						})
						.ButtonContent()
						[
							// The label on the button itself (current
							SNew(STextBlock)
							.Text_Lambda([this, IDHandle, NameHandle]() {
								return GetAudioDeviceDisplayName(IDHandle, NameHandle);
							})
						]
					];
			}
		}
	}

	// plugins
	AtomPluginWidgetManager.BuildAtomCategory(DetailLayout, TEXT("Windows"));
}

void FCriWareWindowsSettingsDetails::HandleAudioDeviceSelected(FString AudioDeviceName, TSharedPtr<IPropertyHandle> IDPropertyHandle, TSharedPtr<IPropertyHandle> NamePropertyHandle)
{
	if (NamePropertyHandle.IsValid())
	{
		NamePropertyHandle->SetValue(AudioDeviceName);
	}

#if WITH_ENGINE
#if PLATFORM_WINDOWS
	// look up device ID from device friendly name and set it to the property
	FAtomRuntimeHandle AtomRuntime = GCriWare->GetMainAtomRuntime();
	if (AtomRuntime.IsValid())
	{
		FAtomRuntimeWindows* Runtime = static_cast<FAtomRuntimeWindows*>(AtomRuntime.GetAtomRuntime());
		const FName* DeviceID = Runtime->GetAvailableAudioDevices().FindKey(AudioDeviceName);
		if (DeviceID)
		{
			IDPropertyHandle->SetValue(*DeviceID);
			return;
		}
	}
#endif
#endif
	
	// else just set the friendly name
	IDPropertyHandle->SetValue(FName(AudioDeviceName));
}

FSlateColor FCriWareWindowsSettingsDetails::HandleAudioDeviceBoxForegroundColor(TSharedPtr<IPropertyHandle> PropertyHandle) const
{
	FString Value;

	if (PropertyHandle->GetValue(Value) == FPropertyAccess::Success)
	{
		if (Value.IsEmpty() || IsValidAudioDeviceName(Value))
		{
			static const FName InvertedForegroundName("InvertedForeground");

			// Return a valid slate color for a valid audio device
			return FAppStyle::GetSlateColor(InvertedForegroundName);
		}
	}

	// Return Red, which means its an invalid audio device
	return FLinearColor::Red;
}

bool FCriWareWindowsSettingsDetails::IsValidAudioDeviceName(const FString& InDeviceName) const
{
	bool bIsValid = false;

#if WITH_ENGINE
#if PLATFORM_WINDOWS
	FAtomRuntimeHandle AtomRuntime = GCriWare->GetMainAtomRuntime();
	if (AtomRuntime)
	{
		TArray<FString> DeviceNames;
		AtomRuntime->GetAudioDeviceList(DeviceNames);

		for (FString& DeviceName : DeviceNames)
		{
			if (InDeviceName == DeviceName)
			{
				bIsValid = true;
				break;
			}
		}
	}
#endif
#endif

	return bIsValid;
}

TSharedRef<SWidget> FCriWareWindowsSettingsDetails::MakeAudioDeviceMenu(const TSharedPtr<IPropertyHandle>& PropertyHandle, const TSharedPtr<IPropertyHandle>& NamePropertyHandle)
{
	FMenuBuilder MenuBuilder(true, nullptr);

#if WITH_ENGINE
#if PLATFORM_WINDOWS
	FAtomRuntimeHandle AtomRuntime = GCriWare->GetMainAtomRuntime();
	if (AtomRuntime)
	{
		TArray<FString> AudioDeviceNames;
		AtomRuntime->GetAudioDeviceList(AudioDeviceNames);

		// Construct the custom menu widget from the list of device names
		MenuBuilder.BeginSection(NAME_None, LOCTEXT("AudioDevicesSectionHeader", "Audio Devices"));
		{
			// add an entry for "Default Device" at the top of the list
			FUIAction DefaultAction(FExecuteAction::CreateRaw(this, &FCriWareWindowsSettingsDetails::HandleAudioDeviceSelected, FString(TEXT("Default Device")), PropertyHandle, NamePropertyHandle));
			MenuBuilder.AddMenuEntry(
				LOCTEXT("AtomDefaultDeviceLabel", "Default Device"),
				FText::FromString(TEXT("")),
				FSlateIcon(),
				DefaultAction
			);

			for (int32 i = 0; i < AudioDeviceNames.Num(); i++)
			{
				FUIAction Action(FExecuteAction::CreateRaw(this, &FCriWareWindowsSettingsDetails::HandleAudioDeviceSelected, AudioDeviceNames[i], PropertyHandle, NamePropertyHandle));
				MenuBuilder.AddMenuEntry(
					FText::FromString(AudioDeviceNames[i]),
					FText::FromString(TEXT("")),
					FSlateIcon(),
					Action
				);
			}
		}
		MenuBuilder.EndSection();
	}
#endif
#endif

	return MenuBuilder.MakeWidget();
}

TSharedRef<IDetailCustomization> FAtomWindowsEndpointSettingsDetails::MakeInstance()
{
	return MakeShareable(new FAtomWindowsEndpointSettingsDetails);
}

void FAtomWindowsEndpointSettingsDetails::CustomizeDetails(IDetailLayoutBuilder& DetailLayout)
{
	// Add a group
	IDetailCategoryBuilder& AtomCategory = DetailLayout.EditCategory(TEXT("Atom"));
	IDetailGroup& SoundRendererGroup = AtomCategory.AddGroup("Sound Renderer", LOCTEXT("SoundRendererLabel", "Sound Renderer"));

	// Put existing property from sub-category to group (UE does not support edition of sub-categories).
	TSharedPtr<IPropertyHandle> IDOverridesHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomWindowsEndpointSettings, AudioDeviceOverrides));
	check(IDOverridesHandle);
	TSharedPtr<IPropertyHandle> NameOverridesHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomWindowsEndpointSettings, AudioDeviceDisplayNameOverrides));
	check(NameOverridesHandle);

	SoundRendererGroup.AddPropertyRow(IDOverridesHandle.ToSharedRef())
		.CustomWidget()
		.NameContent()
		[
			IDOverridesHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		[
			SNew(SComboButton)
			.OnGetMenuContent_Lambda([this, IDOverridesHandle, NameOverridesHandle]() {
				return MakeAudioDeviceMenu(IDOverridesHandle, NameOverridesHandle);
			})
			.ButtonContent()
			[
				// The label on the button itself (current value)
				SNew(STextBlock)
				.Text_Lambda([this, IDOverridesHandle, NameOverridesHandle]() {
					return GetAudioDeviceDisplayName(IDOverridesHandle, NameOverridesHandle);
				})
			]
		];

	TSharedPtr<IPropertyHandle> VibrationOutputHandle = DetailLayout.GetProperty(GET_MEMBER_NAME_CHECKED(UAtomWindowsEndpointSettings, bSendToVibrationOutput));
	check(VibrationOutputHandle);
	SoundRendererGroup.AddPropertyRow(VibrationOutputHandle.ToSharedRef());
}


FText FCriWareWindowsSettingsDetails::GetAudioDeviceDisplayName(const TSharedPtr<IPropertyHandle>& IDPropertyHandle, const TSharedPtr<IPropertyHandle>& NamePropertyHandle)
{
	FName DeviceID;
	IDPropertyHandle->GetValue(DeviceID);

#if WITH_ENGINE
#if	PLATFORM_WINDOWS
	// look for the friendly name of the currently selected device
	FAtomRuntimeHandle AtomRuntime = GCriWare->GetMainAtomRuntime();
	if (AtomRuntime.IsValid())
	{
		FAtomRuntimeWindows* Runtime = static_cast<FAtomRuntimeWindows*>(AtomRuntime.GetAtomRuntime());
		const FString* DeviceNamePtr = Runtime->GetAvailableAudioDevices().Find(DeviceID);
		if (DeviceNamePtr)
		{
			return FText::FromString(*DeviceNamePtr);
		}
		else if (NamePropertyHandle.IsValid())
		{
			// try to fallback to cached name if unavailable (e.g. device is unplugged)
			FString DeviceName;
			NamePropertyHandle->GetValue(DeviceName);

			if (DeviceName.IsEmpty())
			{
				return DeviceID.IsNone() ? LOCTEXT("AtomDefaultDeviceLabel", "Default Device") 
					: FText::Format(LOCTEXT("DisconnectedDeviceName", "{0} (Disconnected)"), { FText::FromName(DeviceID) });
			}
			else
			{
				return DeviceName.StartsWith(TEXT("Default Device")) ? LOCTEXT("AtomDefaultDeviceLabel", "Default Device")
					: FText::Format(LOCTEXT("DisconnectedDeviceName", "{0} (Disconnected)"), { FText::FromString(DeviceName) });
			}
		}
	}
#endif
#endif
	// else, return the current value or "Default Device".
	return LOCTEXT("AtomDefaultDeviceLabel", "Default Device");
}

#undef LOCTEXT_NAMESPACE
