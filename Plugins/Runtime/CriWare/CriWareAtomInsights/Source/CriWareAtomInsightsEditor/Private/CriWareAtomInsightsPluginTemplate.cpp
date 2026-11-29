
#include "CriWareAtomInsightsPluginTemplate.h"

#include "PluginDescriptor.h"

FCriWareAtomInsightsPluginTemplateDescription::FCriWareAtomInsightsPluginTemplateDescription(FText InName, FText InDescription, FString InOnDiskPath)
	: FPluginTemplateDescription(InName, InDescription, InOnDiskPath, /*bCanContainContent=*/ true, EHostType::EditorAndProgram)
{
}

void FCriWareAtomInsightsPluginTemplateDescription::UpdatePluginNameTextWhenTemplateSelected(FText& OutPluginNameText)
{
	OutPluginNameText = FText::FromString("AtomInsightsTemplate");
}

void FCriWareAtomInsightsPluginTemplateDescription::UpdatePluginNameTextWhenTemplateUnselected(FText& OutPluginNameText)
{
	OutPluginNameText = FText::GetEmpty();
}

void FCriWareAtomInsightsPluginTemplateDescription::CustomizeDescriptorBeforeCreation(FPluginDescriptor& Descriptor)
{
	FPluginReferenceDescriptor& NewPluginRefDesc = Descriptor.Plugins.AddDefaulted_GetRef();
	
	NewPluginRefDesc.Name = "CriWareAtomInsights";
	NewPluginRefDesc.bEnabled = true;
	NewPluginRefDesc.bOptional = false;
}
