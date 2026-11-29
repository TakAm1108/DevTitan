
#pragma once

#include "Internationalization/Text.h"
#include "Math/UnrealMathUtility.h"

#include "AtomInsightsStyle.h"
#include "AtomInsightsTypes.h"
#if WITH_ENGINE
#include "Atom/AtomUtility.h"
#endif // WITH_ENGINE

namespace Atom::Insights
{
	class AtomInsightsUtils
	{
	public:
		static FText ConvertToDecibelsText(const float InAmplitude)
		{
			if (FMath::IsNearlyEqual(InAmplitude, 1.0f))
			{
				return FText::AsNumber(0.0f, FSlateStyle::Get().GetAmpFloatFormat());
			}
			else if (FMath::IsNearlyZero(InAmplitude))
			{
				static const FText MinusInifinityDbText = INVTEXT("-∞");
				return MinusInifinityDbText;
			}

			return FText::AsNumber(::Atom::ConvertToDecibels(InAmplitude), FSlateStyle::Get().GetAmpFloatFormat());
		}

		static FString ResolveObjectDisplayName(const FString& InObjectPath)
		{
			const FSoftObjectPath SoftObjectPath = FSoftObjectPath(InObjectPath);

			if (SoftObjectPath.IsAsset())
			{
				return SoftObjectPath.GetAssetName();
			}
			else if (SoftObjectPath.IsSubobject())
			{
				FString Left;
				FString Right;
				if (SoftObjectPath.GetSubPathString().Split(".", &Left, &Right, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
				{
					return Right;
				}
			}

			return InObjectPath;
		}
	};
} // namespace
