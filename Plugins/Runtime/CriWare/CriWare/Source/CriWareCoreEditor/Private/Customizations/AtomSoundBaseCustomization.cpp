/****************************************************************************
 *
 * CRI Middleware SDK
 *
 * Copyright (c) 2021 CRI Middleware Co., Ltd.
 *
 * Library  : CRIWARE plugin for Unreal Engine
 * Module   : CriWareCoreEditor
 * File     : AtomSoundBaseCustomization.cpp
 *
 ****************************************************************************/

#include "AtomSoundBaseCustomization.h"

#include "Widgets/Text/STextBlock.h"
#include "PropertyRestriction.h"
#include "IDetailChildrenBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailCategoryBuilder.h"
#include "DetailWidgetRow.h"
#include "IDetailPropertyRow.h"
#include "AssetRegistry/AssetData.h"
#include "AssetThumbnail.h"
#include "SAssetDropTarget.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "PropertyCustomizationHelpers.h"

#include "Atom/Atom.h"
#include "Atom/AtomSoundCue.h"
#include "Atom/AtomSoundWave.h"

#include "Widgets/SAssetView.h"

#define LOCTEXT_NAMESPACE "AtomSoundBase"

namespace AtomSoundBaseUtils
{
	bool IsPropertyValueChildOf(TSharedPtr<IPropertyHandle> InProp, const UStruct* Class)
	{
		if (InProp.IsValid())
		{
			FAssetData Val;
			InProp->GetValue(Val);
			return (Val.IsValid() && Val.GetClass()->IsChildOf(Class));
		}
		return false;
	}

	bool IsClassChildOfPropertyClass(const UStruct* Class, TSharedPtr<IPropertyHandle> InProp)
	{
		if (InProp.IsValid())
		{
			auto Prop = CastField<FObjectProperty>(InProp->GetProperty());
			if (Prop)
			{
				return (Prop && Class->IsChildOf(Prop->PropertyClass));
			}

			auto SoftProp = CastField<FSoftObjectProperty>(InProp->GetProperty());
			if (SoftProp)
			{
				return (SoftProp && Class->IsChildOf(SoftProp->PropertyClass));
			}

			// in case it's the UAtomSoundAsset interface we use the UAtomSoundBank as wild card.
			auto InterProp = CastField<FInterfaceProperty>(InProp->GetProperty());
			if (Class->GetOwnerClass()->ImplementsInterface(InterProp->InterfaceClass))
			{
				return (InterProp && Class->IsChildOf(UAtomSoundBank::StaticClass()));
			}
		}
		return false;
	}

	UObject* GetValueAsObject(TSharedPtr<IPropertyHandle> PropertyHandle)
	{
		UObject* Object = nullptr;
		PropertyHandle->GetValue(Object);

		if (Object == nullptr)
		{
			// Check to see if it's pointing to an unloaded object
			FString CurrentObjectPath;
			PropertyHandle->GetValueAsFormattedString(CurrentObjectPath);

			if (CurrentObjectPath.Len() > 0 && CurrentObjectPath != TEXT("None"))
			{
				FSoftObjectPath SoftObjectPath = FSoftObjectPath(CurrentObjectPath);
				Object = SoftObjectPath.TryLoad();
			}
		}

		return Object;
	}

	UClass* GetPropertyClass(TSharedPtr<IPropertyHandle> InProp)
	{
		if (InProp.IsValid())
		{
			auto Prop = CastField<FObjectProperty>(InProp->GetProperty());
			if (Prop)
			{
				return Prop->PropertyClass;
			}
		}

		auto SoftProp = CastField<FSoftObjectProperty>(InProp->GetProperty());
		if (SoftProp)
		{
			return SoftProp->PropertyClass;
		}

		// in case it's the UAtomSoundAsset interface we use the UAtomSoundBank as wild card.
		auto InterProp = CastField<FInterfaceProperty>(InProp->GetProperty());
		if (UAtomSoundAsset::StaticClass()->ImplementsInterface(InterProp->InterfaceClass))
		{
			return UAtomSoundBank::StaticClass();
		}

		return nullptr;
	}
}

/* FAtomSoundBaseCustomization class
 *****************************************************************************/

TSharedRef<IPropertyTypeCustomization> FAtomSoundBaseCustomization::MakeInstance()
{
	return MakeShareable(new FAtomSoundBaseCustomization);
}

void FAtomSoundBaseCustomization::CustomizeHeader(TSharedRef<IPropertyHandle> StructPropertyHandle, class FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& StructCustomizationUtils)
{
	if (!IsMapKeyHandle(StructPropertyHandle))
	{
		// Property handle here is the base struct. We are going to hide it since we're showing it's properties directly.
		StructPropertyHandle->MarkHiddenByCustomization();
		return;
	}

	UClass* PropertyClass = AtomSoundBaseUtils::GetPropertyClass(StructPropertyHandle);
	if (!CanCustomize(PropertyClass))
	{
		HeaderRow
			.NameContent()
			[
				StructPropertyHandle->CreatePropertyNameWidget()
			]
			.ValueContent()
			[
				StructPropertyHandle->CreatePropertyValueWidget()
			];
		return;
	}

	CustomizeRow(StructPropertyHandle, HeaderRow);
}

void FAtomSoundBaseCustomization::CustomizeChildren(TSharedRef<IPropertyHandle> StructPropertyHandle, class IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& StructCustomizationUtils)
{
	if (IsMapKeyHandle(StructPropertyHandle))
	{
		return;
	}

	UClass* PropertyClass = AtomSoundBaseUtils::GetPropertyClass(StructPropertyHandle);

	// Sound type without bank are not customized.
	if (!CanCustomize(PropertyClass))
	{
		TSharedRef<SWidget> NameContentWidget = StructPropertyHandle->CreatePropertyNameWidget();

		ChildBuilder.AddCustomRow(FText::GetEmpty())
			.DragDropHandler(MakeShared<FAtomSoundArrayReorderHandler>(StructPropertyHandle, NameContentWidget))
			.NameContent()
			[
				NameContentWidget
			]
			.ValueContent()
			[
				StructPropertyHandle->CreatePropertyValueWidget()
			];
		return;
	}

	CustomizeRow(StructPropertyHandle, ChildBuilder.AddCustomRow(FText::GetEmpty()));
}

void FAtomSoundBaseCustomization::CustomizeRow(TSharedRef<IPropertyHandle> StructPropertyHandle, class FDetailWidgetRow& Row)
{
	UClass* PropertyClass = AtomSoundBaseUtils::GetPropertyClass(StructPropertyHandle);

	// Get handle to layout builder to enable adding properties to categories
	//IDetailLayoutBuilder& LayoutBuilder = ChildBuilder.GetParentCategory().GetParentLayout();

	SoundBaseHandle = StructPropertyHandle;

	// Create a fake sound property to show sound bank and select property from it.
	SoundBankHolder = CreateSoundBankPropertyHolder(PropertyClass);
	SoundBankHandle = SoundBankHolder.Get()->GetProperty();
	SoundBankHandle->SetPropertyDisplayName(SoundBaseHandle->GetPropertyDisplayName());

	// Set default value
	UObject* SoundBaseObject = AtomSoundBaseUtils::GetValueAsObject(SoundBaseHandle);
	if (UAtomSoundCue* Cue = Cast<UAtomSoundCue>(SoundBaseObject))
	{
		SoundBankHandle->SetValue(Cue->CueSheet, EPropertyValueSetFlags::NotTransactable);
	}
	else if (UAtomSoundWave* Wave = Cast<UAtomSoundWave>(SoundBaseObject))
	{
		SoundBankHandle->SetValue(Wave->WaveBank, EPropertyValueSetFlags::NotTransactable);
	}
	else if (UAtomSoundBase* Sound = Cast<UAtomSoundBase>(SoundBaseObject))
	{
		SoundBankHandle->SetValue(Sound, EPropertyValueSetFlags::NotTransactable);
	}
	else
	{
		SoundBankHandle->SetValue((UObject*)nullptr, EPropertyValueSetFlags::NotTransactable);
	}

	SoundBankHandle->SetOnPropertyValueChanged(FSimpleDelegate::CreateSP(this, &FAtomSoundBaseCustomization::OnSoundBankPropertyChanged));

	int32 ElementIndex = StructPropertyHandle->GetIndexInArray();
	TSharedPtr<SWidget> InsertDeleteDuplicateButtons;
	if (TSharedPtr<IPropertyHandle> ParentHandle = StructPropertyHandle->GetParentHandle(); !IsMapKeyHandle(StructPropertyHandle) && ParentHandle.IsValid() && ElementIndex != INDEX_NONE)
	{
		if (TSharedPtr<IPropertyHandleArray> ParentArrayHandle = ParentHandle->AsArray())
		{
			InsertDeleteDuplicateButtons = PropertyCustomizationHelpers::MakeInsertDeleteDuplicateButton(
				FExecuteAction::CreateLambda([ParentArrayHandle, ElementIndex]() { ParentArrayHandle->Insert(ElementIndex); }),
				FExecuteAction::CreateLambda([ParentArrayHandle, ElementIndex]() { ParentArrayHandle->DeleteItem(ElementIndex); }),
				FExecuteAction::CreateLambda([ParentArrayHandle, ElementIndex]() { ParentArrayHandle->DuplicateItem(ElementIndex); })
			);
		}
		else if (TSharedPtr<IPropertyHandleSet> ParentSetHandle = ParentHandle->AsSet())
		{
			InsertDeleteDuplicateButtons = PropertyCustomizationHelpers::MakeInsertDeleteDuplicateButton(
				FExecuteAction(),
				FExecuteAction::CreateLambda([ParentSetHandle, ElementIndex]() { ParentSetHandle->DeleteItem(ElementIndex); }),
				FExecuteAction()
			);
		}
		else if (TSharedPtr<IPropertyHandleMap> ParentMapHandle = ParentHandle->AsMap())
		{
			InsertDeleteDuplicateButtons = PropertyCustomizationHelpers::MakeInsertDeleteDuplicateButton(
				FExecuteAction(),
				FExecuteAction::CreateLambda([ParentMapHandle, ElementIndex]() { ParentMapHandle->DeleteItem(ElementIndex); }),
				FExecuteAction()
			);
		}
	}

	// Setup a sub-object picker to select inner AtomSoundBase from any AtomSoundBank.
	FSubObjectPickerConfig Config;
	Config.ParentHandle = SoundBankHandle;
	Config.ObjectHandle = SoundBaseHandle;
	Config.OnGetSubObjects = FOnGetSubObjectAssets::CreateLambda([this](TSharedPtr<IPropertyHandle>, TArray<FAssetData>& Assets)
		{
			if (SoundBankHolder.IsValid())
			{
				for (int Index = 0; Index < SoundBankHolder->GetNumSubObjects(); Index++)
				{
					Assets.Add(SoundBankHolder->GetSubObject(Index));
				}
			}
		});
	Config.bOpenAssetOnDoubleClick = true;
	Config.bAllowAssetDragging = true;
	Config.bAllowAssetDropping = true;

	SoundBasePicker = MakeShared<FSubObjectPicker>(Config);
	auto ValueWidget = SoundBasePicker->CreateSubObjectPropertyValueWidget();
	ValueWidget->SetEnabled(TAttribute<bool>::CreateSP(this, &FAtomSoundBaseCustomization::IsSoundPickerEnabled));

	TWeakPtr<FAtomSoundBaseCustomization> WeakThisPtr = StaticCastWeakPtr<FAtomSoundBaseCustomization>(AsWeak());

	TSharedRef<SWidget> NameContentWidget =
		SNew(SWidgetSwitcher)
		.WidgetIndex_Lambda([WeakThisPtr]()
		{
			TSharedPtr<FAtomSoundBaseCustomization> Pinned = WeakThisPtr.Pin();
			return (Pinned.IsValid() && Pinned->IsSoundBankSelected() == EVisibility::Visible) ? 1 : 0;
		})
		+ SWidgetSwitcher::Slot()
		[
			SoundBankHandle->CreatePropertyNameWidget()
		]
		+ SWidgetSwitcher::Slot()
		[
			SNew(STextBlock)
			.Text_Lambda([WeakThisPtr]()
			{
				TSharedPtr<FAtomSoundBaseCustomization> Pinned = WeakThisPtr.Pin();
				if (!Pinned.IsValid())
				{
					return FText::GetEmpty();
				}

				FText PropertyName = Pinned->SoundBaseHandle.IsValid() ? Pinned->SoundBaseHandle->GetPropertyDisplayName() : LOCTEXT("AtomSoundBaseDetailLabel", "Sound");
				return	AtomSoundBaseUtils::IsPropertyValueChildOf(Pinned->SoundBankHandle, UAtomCueSheet::StaticClass()) ? FText::Format(LOCTEXT("AtomSoundBaseDetailCueLabel", "{0} (Cue)"), PropertyName) :
						AtomSoundBaseUtils::IsPropertyValueChildOf(Pinned->SoundBankHandle, UAtomWaveBank::StaticClass()) ? FText::Format(LOCTEXT("AtomSoundBaseDetailWaveLabel", "{0} (Wave)"), PropertyName) :
						FText::Format(LOCTEXT("AtomSoundBaseDetailLabel", "{0} (Sound)"), PropertyName);
			})
			.ToolTipText_Lambda([WeakThisPtr]()
			{
				TSharedPtr<FAtomSoundBaseCustomization> Pinned = WeakThisPtr.Pin();
				if (!Pinned.IsValid())
				{
					return FText::GetEmpty();
				}

				return	AtomSoundBaseUtils::IsPropertyValueChildOf(Pinned->SoundBankHandle, UAtomCueSheet::StaticClass()) ? LOCTEXT("AtomSoundBaseDetailCueTooltip", "The cue in the AtomCueSheet to use.") :
						AtomSoundBaseUtils::IsPropertyValueChildOf(Pinned->SoundBankHandle, UAtomWaveBank::StaticClass()) ? LOCTEXT("AtomSoundBaseDetailWaveTooltip", "The wave in the AtomWaveBank to use.") :
						LOCTEXT("AtomSoundBaseDetailTooltip", "The sound to use.");
			})
			.Font(IDetailLayoutBuilder::GetDetailFont())
		];

	Row
		.DragDropHandler(MakeShared<FAtomSoundArrayReorderHandler>(StructPropertyHandle, NameContentWidget))
		.NameContent()
		[
			NameContentWidget
		]
		.ValueContent()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				.Padding(0.f, 0.f, 0.f, 2.f)
				[
					SNew(SAssetDropTarget)
					.OnAreAssetsAcceptableForDropWithReason_Lambda([&](TArrayView<FAssetData> InAssets, FText& OutReason) -> bool
					{
						if (InAssets.Num() > 0)
						{
							return AtomSoundBaseUtils::IsClassChildOfPropertyClass(InAssets[0].GetClass(), SoundBankHandle)
								|| OnIsAssetAcceptableForDropWithReason(InAssets[0], OutReason);
						}
						return false;
					})
					.OnAssetsDropped_Lambda([&](const FDragDropEvent& Event, TArrayView<FAssetData> InAssets) -> void
					{
						if (InAssets.Num() > 0)
						{
							if (AtomSoundBaseUtils::IsClassChildOfPropertyClass(InAssets[0].GetClass(), SoundBankHandle))
							{
								SoundBankHandle->SetValue(InAssets[0]);
								SoundBaseHandle->SetValue((UObject*)nullptr);
								//SoundBasePicker-> null
							}
							else
							{
								OnAssetDropped(Event, InAssets[0]);
							}
						}
					})
					.Content()
					[
						SoundBankHandle->CreatePropertyValueWidget()
					]
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					SNew(SBox)
					.Visibility(TAttribute<EVisibility>(this, &FAtomSoundBaseCustomization::IsSoundBankSelected))
					[
						ValueWidget
					]
				]
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(FMargin(4.0f, 0.0f))
			[
				InsertDeleteDuplicateButtons.IsValid() ? InsertDeleteDuplicateButtons.ToSharedRef() : SNullWidget::NullWidget
			]
		];
}

bool FAtomSoundBaseCustomization::CanCustomize(UClass* PropertyClass)
{
	if (PropertyClass == UAtomSoundBase::StaticClass()
		|| PropertyClass == UAtomSoundWave::StaticClass()
		|| PropertyClass == UAtomSoundCue::StaticClass())
	{
		return true;
	}

	return false;
}

bool FAtomSoundBaseCustomization::IsMapKeyHandle(const TSharedRef<IPropertyHandle>& Handle) const
{
	if (TSharedPtr<IPropertyHandle> ParentHandle = Handle->GetParentHandle())
	{
		if (FMapProperty* MapProp = CastField<FMapProperty>(ParentHandle->GetProperty()))
		{
			return MapProp->KeyProp == Handle->GetProperty() || MapProp->ValueProp == Handle->GetProperty();
		}
	}
	return false;
}

bool FAtomSoundBaseCustomization::IsSoundPickerEnabled() const
{
	FAssetData AssetData;
	if (SoundBankHandle.IsValid() && SoundBankHandle->IsValidHandle())
	{
		SoundBankHandle->GetValue(AssetData);
	}
	return AssetData.IsValid();
}

bool FAtomSoundBaseCustomization::OnIsAssetAcceptableForDropWithReason(const FAssetData& Asset, FText& OutReason)
{
	if (SoundBaseHandle.IsValid() && SoundBaseHandle->IsValidHandle())
	{
		return AtomSoundBaseUtils::IsClassChildOfPropertyClass(Asset.GetClass(), SoundBaseHandle);
	}
	return false;
}

void FAtomSoundBaseCustomization::OnAssetDropped(const FDragDropEvent&, const FAssetData& Asset)
{
	if (SoundBaseHandle.IsValid() && SoundBaseHandle->IsValidHandle())
	{
		if (Asset.IsValid())
		{
			UClass* AssetClass = Asset.GetClass();
			// Set bank default value
			if (AssetClass == UAtomSoundCue::StaticClass() ||
				AssetClass == UAtomSoundWave::StaticClass() ||
				AssetClass == UAtomSoundBase::StaticClass())
			{
				SoundBankHandle->SetValue(Asset);
			}
			else
			{
				SoundBankHandle->SetValue((UObject*)nullptr);;
			}

			SoundBaseHandle->SetValue(Asset);
		}
	}
}

EVisibility FAtomSoundBaseCustomization::IsSoundBankSelected() const
{
	if (!AtomSoundBaseUtils::IsPropertyValueChildOf(SoundBankHandle, UAtomSoundBank::StaticClass()))
	{
		return EVisibility::Collapsed;
	}

	return EVisibility::Visible;
}

void FAtomSoundBaseCustomization::OnSoundBankPropertyChanged()
{
	if (auto Holder = Cast<UAtomSoundBankPropertyHolder_Internal>(SoundBankHolder.Get()))
	{
		if (UAtomSoundBase* SoundBase = Cast<UAtomSoundBase>(Holder->GetAsSoundBase()))
		{
			SoundBaseHandle->SetValue(SoundBase);
		}
	}
}

TStrongObjectPtr<UParentObjectPropertyHolder_Base> FAtomSoundBaseCustomization::CreateSoundBankPropertyHolder(UClass* PropertyClass)
{
	TStrongObjectPtr<UParentObjectPropertyHolder_Base> PropertyHolderPtr;
	if (PropertyClass == UAtomSoundWave::StaticClass())
	{
		auto BankHolder = NewObject<UAtomWaveBankPropertyHolder_Internal>();
		BankHolder->Init();
		PropertyHolderPtr = TStrongObjectPtr<UParentObjectPropertyHolder_Base>(BankHolder);
	}
	else if (PropertyClass == UAtomSoundCue::StaticClass())
	{
		auto BankHolder = NewObject<UAtomCueSheetPropertyHolder_Internal>();
		BankHolder->Init();
		PropertyHolderPtr = TStrongObjectPtr<UParentObjectPropertyHolder_Base>(BankHolder);
	}
	else
	{
		auto BankHolder = NewObject<UAtomSoundBankPropertyHolder_Internal>();
		BankHolder->Init();
		PropertyHolderPtr = TStrongObjectPtr<UParentObjectPropertyHolder_Base>(BankHolder);
	}

	return PropertyHolderPtr;
}

#undef LOCTEXT_NAMESPACE
