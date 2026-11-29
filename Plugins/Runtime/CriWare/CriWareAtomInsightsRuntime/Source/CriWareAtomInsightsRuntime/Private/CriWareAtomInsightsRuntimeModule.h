// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once 

#include "Modules/ModuleInterface.h"

namespace Atom::Insights
{
	class FCriWareAtomInsightsRuntimeModule final : public IModuleInterface
	{
	public:
		FCriWareAtomInsightsRuntimeModule() = default;
		virtual ~FCriWareAtomInsightsRuntimeModule() = default;

		FCriWareAtomInsightsRuntimeModule(const FCriWareAtomInsightsRuntimeModule&) = delete;
		FCriWareAtomInsightsRuntimeModule& operator=(const FCriWareAtomInsightsRuntimeModule&) = delete;
		FCriWareAtomInsightsRuntimeModule(FCriWareAtomInsightsRuntimeModule&&) = delete;
		FCriWareAtomInsightsRuntimeModule& operator=(FCriWareAtomInsightsRuntimeModule&&) = delete;

		virtual void StartupModule() override;
		virtual void ShutdownModule() override;
	};
} // namespace
