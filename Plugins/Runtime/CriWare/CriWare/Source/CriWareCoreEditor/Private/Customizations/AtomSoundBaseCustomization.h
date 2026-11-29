/****************************************************************************
 *
 * CRI Middleware SDK
 *
 * Copyright (c) 2021 CRI Middleware Co., Ltd.
 *
 * Library  : CRIWARE plugin for Unreal Engine
 * Module   : CriWareCoreEditor
 * File     : AtomSoundBaseCustomization.h
 *
 ****************************************************************************/

#pragma once

#include "CoreMinimal.h"
#include "Layout/Visibility.h"
#include "IPropertyTypeCustomization.h"
#include "IDetailCustomNodeBuilder.h"
#include "IDetailDragDropHandler.h"
#include "DragAndDrop/DecoratedDragDropOp.h"
#include "PropertyHandle.h"

#include "Atom/Atom.h"
#include "Atom/AtomSoundBase.h"
#include "Atom/AtomSoundBank.h"
#include "Atom/AtomWaveBank.h"
#include "Atom/AtomCueSheet.h"

#include "Customizations/SubObjectPicker.h"

/** Customization for AtomSoundBase properties with any derived type support. */
class FAtomSoundBaseCustomization
	: public IPropertyTypeCustomization
{
public:

	static TSharedRef<IPropertyTypeCustomization> MakeInstance();

	//~ Begin IPropertyTypeCustomization
	virtual void CustomizeHeader(TSharedRef<IPropertyHandle> PropertyHandle, class FDetailWidgetRow& HeaderRow, IPropertyTypeCustomizationUtils& CustomizationUtils) override;
	virtual void CustomizeChildren(TSharedRef<IPropertyHandle> StructPropertyHandle, class IDetailChildrenBuilder& ChildBuilder, IPropertyTypeCustomizationUtils& StructCustomizationUtils) override;
	//~ End IPropertyTypeCustomization

private:

	void CustomizeRow(TSharedRef<IPropertyHandle> StructPropertyHandle, class FDetailWidgetRow& Row);
	bool CanCustomize(UClass* PropertyClass);
	bool IsMapKeyHandle(const TSharedRef<IPropertyHandle>& Handle) const;
	TStrongObjectPtr<UParentObjectPropertyHolder_Base> CreateSoundBankPropertyHolder(UClass* PropertyClass);

	/** local sound bank. */
	TStrongObjectPtr<UParentObjectPropertyHolder_Base> SoundBankHolder;

	/** AtomSoundBank to select sound from. */
	TSharedPtr<IPropertyHandle> SoundBankHandle;

	/** AtomSoundBase being edited. */
	TSharedPtr<IPropertyHandle> SoundBaseHandle;

	/** The sub-object picker. */
	TSharedPtr<FSubObjectPicker> SoundBasePicker;

	bool IsSoundPickerEnabled() const;

	EVisibility IsSoundBankSelected() const;

	void OnSoundBankPropertyChanged();
	//void OnSoundBasePropertyChanged();

	// SAssetView
	bool OnIsAssetAcceptableForDropWithReason(const FAssetData& Asset, FText& OutReason);
	void OnAssetDropped(const FDragDropEvent&, const FAssetData& Asset);
};

class FAtomSoundArrayDragDropOp : public FDecoratedDragDropOp
{
public:
	DRAG_DROP_OPERATOR_TYPE(FAtomSoundArrayDragDropOp, FDecoratedDragDropOp)

	static TSharedRef<FAtomSoundArrayDragDropOp> New(TSharedPtr<IPropertyHandle> InParentHandle, TSharedPtr<IPropertyHandleArray> InParentArrayHandle, int32 InSourceIndex)
	{
		TSharedRef<FAtomSoundArrayDragDropOp> Op = MakeShared<FAtomSoundArrayDragDropOp>();
		Op->ParentHandleForComparison = InParentHandle;
		Op->ParentArrayHandle = InParentArrayHandle;
		Op->SourceIndex = InSourceIndex;
		Op->SetValidTarget(false);
		Op->SetupDefaults();
		Op->Construct();
		return Op;
	}

	void SetValidTarget(bool bIsValidTarget)
	{
		if (bIsValidTarget)
		{
			CurrentHoverText = NSLOCTEXT("AtomSoundArrayDragDrop", "PlaceRowHere", "Place Row Here");
			CurrentIconBrush = FAppStyle::GetBrush("Graph.ConnectorFeedback.OK");
		}
		else
		{
			CurrentHoverText = NSLOCTEXT("AtomSoundArrayDragDrop", "CannotPlaceRowHere", "Cannot Place Row Here");
			CurrentIconBrush = FAppStyle::GetBrush("Graph.ConnectorFeedback.Error");
		}
	}

	TSharedPtr<IPropertyHandle> ParentHandleForComparison;
	TSharedPtr<IPropertyHandleArray> ParentArrayHandle;
	int32 SourceIndex = INDEX_NONE;
};

class FAtomSoundArrayReorderHandler : public IDetailDragDropHandler
{
public:
	FAtomSoundArrayReorderHandler(TSharedPtr<IPropertyHandle> InElementHandle, TSharedPtr<SWidget> InRowGeometrySource)
		: ElementHandle(InElementHandle)
		, RowGeometrySourceWeak(InRowGeometrySource)
		, bIsArrayElement(InElementHandle.IsValid()
			&& InElementHandle->GetIndexInArray() != INDEX_NONE
			&& InElementHandle->GetParentHandle().IsValid()
			&& InElementHandle->GetParentHandle()->AsArray().IsValid())
	{
	}

	virtual bool UseHandleWidget() const override
	{
		return bIsArrayElement;
	}

	virtual TSharedPtr<FDragDropOperation> CreateDragDropOperation() const override
	{
		TSharedPtr<IPropertyHandle> ParentHandle = ElementHandle.IsValid() ? ElementHandle->GetParentHandle() : nullptr;
		TSharedPtr<IPropertyHandleArray> ArrayHandle = ParentHandle.IsValid() ? ParentHandle->AsArray() : nullptr;
		int32 SourceIndex = ElementHandle.IsValid() ? ElementHandle->GetIndexInArray() : INDEX_NONE;

		return FAtomSoundArrayDragDropOp::New(ParentHandle, ArrayHandle, SourceIndex);
	}

	static int32 ComputeFinalIndex(int32 SourceIndex, int32 TargetHoverIndex, EItemDropZone DropZone)
	{
		return (DropZone == EItemDropZone::AboveItem)
			? ((SourceIndex < TargetHoverIndex) ? TargetHoverIndex - 1 : TargetHoverIndex)
			: ((SourceIndex < TargetHoverIndex) ? TargetHoverIndex : TargetHoverIndex + 1);
	}

	EItemDropZone ComputeHalfSplitZone(const FDragDropEvent& DragDropEvent, EItemDropZone FallbackZone) const
	{
		TSharedPtr<SWidget> RowWidget = RowGeometrySourceWeak.Pin();
		if (!RowWidget.IsValid())
		{
			return FallbackZone;
		}

		const FGeometry& Geometry = RowWidget->GetTickSpaceGeometry();
		const float LocalY = Geometry.AbsoluteToLocal(DragDropEvent.GetScreenSpacePosition()).Y;

		return (LocalY < Geometry.GetLocalSize().Y * 0.5f) ? EItemDropZone::AboveItem : EItemDropZone::BelowItem;
	}

	virtual TOptional<EItemDropZone> CanAcceptDrop(const FDragDropEvent& DragDropEvent, EItemDropZone DropZone) const override
	{
		TSharedPtr<FAtomSoundArrayDragDropOp> Op = DragDropEvent.GetOperationAs<FAtomSoundArrayDragDropOp>();
		if (!Op.IsValid() || !ElementHandle.IsValid())
		{
			return TOptional<EItemDropZone>();
		}

		const EItemDropZone RealZone = ComputeHalfSplitZone(DragDropEvent, DropZone);

		const int32 SourceIndex = Op->SourceIndex;
		const int32 TargetHoverIndex = ElementHandle->GetIndexInArray();

		bool bValid = SourceIndex != INDEX_NONE
			&& TargetHoverIndex != INDEX_NONE
			&& SourceIndex != TargetHoverIndex
			&& ElementHandle->GetParentHandle().IsValid()
			&& Op->ParentHandleForComparison.IsValid()
			&& ElementHandle->GetParentHandle()->IsSamePropertyNode(Op->ParentHandleForComparison);

		if (bValid)
		{
			const int32 FinalIndex = ComputeFinalIndex(SourceIndex, TargetHoverIndex, RealZone);
			bValid = (FinalIndex != SourceIndex);
		}

		Op->SetValidTarget(bValid);

		return bValid ? TOptional<EItemDropZone>(RealZone) : TOptional<EItemDropZone>();
	}

	virtual bool AcceptDrop(const FDragDropEvent& DragDropEvent, EItemDropZone DropZone) const override
	{
		// DropZone reçu ici est déjà la RealZone renvoyée par CanAcceptDrop
		// (le moteur redonne le dernier mot à la ligne, cf. STableRow::OnDrop)
		if (DropZone == EItemDropZone::OntoItem)
		{
			return false;
		}

		TSharedPtr<FAtomSoundArrayDragDropOp> Op = DragDropEvent.GetOperationAs<FAtomSoundArrayDragDropOp>();
		if (!Op.IsValid() || !ElementHandle.IsValid())
		{
			return false;
		}

		TSharedPtr<IPropertyHandleArray> ArrayHandle = Op->ParentArrayHandle;
		if (!ArrayHandle.IsValid())
		{
			return false;
		}

		const int32 SourceIndex = Op->SourceIndex;
		const int32 TargetHoverIndex = ElementHandle->GetIndexInArray();

		if (SourceIndex == INDEX_NONE || TargetHoverIndex == INDEX_NONE || SourceIndex == TargetHoverIndex)
		{
			return false;
		}

		int32 FinalIndex = ComputeFinalIndex(SourceIndex, TargetHoverIndex, DropZone);

		uint32 NumElements = 0;
		ArrayHandle->GetNumElements(NumElements);
		FinalIndex = FMath::Clamp(FinalIndex, 0, (int32)NumElements - 1);

		if (FinalIndex == SourceIndex)
		{
			return false;
		}

		return ArrayHandle->MoveElementTo(SourceIndex, FinalIndex) == FPropertyAccess::Success;
	}

private:
	TSharedPtr<IPropertyHandle> ElementHandle;
	TWeakPtr<SWidget> RowGeometrySourceWeak;
	bool bIsArrayElement = false;
};