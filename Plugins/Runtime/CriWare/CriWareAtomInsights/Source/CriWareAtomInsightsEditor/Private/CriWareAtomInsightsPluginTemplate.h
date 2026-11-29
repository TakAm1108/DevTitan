
#pragma once

#include "Features/IPluginsEditorFeature.h"

#define UE_API CRIWAREATOMINSIGHTSEDITOR_API

/**
 * Used to create custom templates for Atom Insights.
 */
struct FCriWareAtomInsightsPluginTemplateDescription : FPluginTemplateDescription
{
	UE_API FCriWareAtomInsightsPluginTemplateDescription(FText InName, FText InDescription, FString InOnDiskPath);
	
	// FPluginTemplateDescription overrides
	UE_API virtual void UpdatePluginNameTextWhenTemplateSelected(FText& OutPluginNameText) override;
	UE_API virtual void UpdatePluginNameTextWhenTemplateUnselected(FText& OutPluginNameText) override;
	UE_API virtual void CustomizeDescriptorBeforeCreation(FPluginDescriptor& Descriptor) override;
};

#undef UE_API
