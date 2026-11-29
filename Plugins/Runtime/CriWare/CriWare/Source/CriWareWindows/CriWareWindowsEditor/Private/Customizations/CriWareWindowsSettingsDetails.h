/****************************************************************************
*
* CRI Middleware SDK
*
* Copyright (c) 2021 CRI Middleware Co., Ltd.
*
* Library  : CRIWARE plugin for Unreal Engine 4
* Module   : CriWareWindowsEditor
* File     : CriWareWindowsSettingsDetails.h
*
****************************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Layout/Visibility.h"
#include "Input/Reply.h"
#include "IDetailCustomization.h"
#include "IPropertyTypeCustomization.h"
#include "PropertyHandle.h"

#include "Customizations/AtomTargetPlatformCustomization.h"

// Forward Declarations
class IDetailLayoutBuilder;
class FCriWareNameSelectorGenerator;

class CRIWAREWINDOWSEDITOR_API FCriWareWindowsSettingsDetails
	: public IDetailCustomization
{
public:

	// Makes a new instance of this detail layout class
	static TSharedRef<IDetailCustomization> MakeInstance();

	// IDetailCustomization interface
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;
	// End of IDetailCustomization interface

private:

	/** Handles when a new audio device is selected from list of available audio devices. */
	void HandleAudioDeviceSelected(FString AudioDeviceName, TSharedPtr<IPropertyHandle> IDPropertyHandle, TSharedPtr<IPropertyHandle> NamePropertyHandle);

	/** Handles changing the foreground color of the audio device box. */
	FSlateColor HandleAudioDeviceBoxForegroundColor(TSharedPtr<IPropertyHandle> PropertyHandle) const;

protected:

	/** Checks if the device name is valid. */
	bool IsValidAudioDeviceName(const FString& InDeviceName) const;

	/** Creates a widget for the audio device picker. */
	TSharedRef<SWidget> MakeAudioDeviceMenu(const TSharedPtr<IPropertyHandle>& PropertyHandle, const TSharedPtr<IPropertyHandle>& NamePropertyHandle);

	FText GetAudioDeviceDisplayName(const TSharedPtr<IPropertyHandle>& PropertyHandle, const TSharedPtr<IPropertyHandle>& NamePropertyHandle);

private:

	/** */
	FAtomPluginWidgetManager AtomPluginWidgetManager;
};

class CRIWAREWINDOWSEDITOR_API FAtomWindowsEndpointSettingsDetails
	: public FCriWareWindowsSettingsDetails
{
public:

	// Makes a new instance of this detail layout class
	static TSharedRef<IDetailCustomization> MakeInstance();

	// IDetailCustomization interface
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailLayout) override;
	// End of IDetailCustomization interface
};
