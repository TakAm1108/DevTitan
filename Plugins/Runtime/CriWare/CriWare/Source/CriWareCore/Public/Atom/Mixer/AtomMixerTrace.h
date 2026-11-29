#pragma once 

#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Trace/Trace.h"

#ifndef	ATOM_PROFILERTRACE_ENABLED
#define ATOM_PROFILERTRACE_ENABLED UE_TRACE_ENABLED && !UE_BUILD_SHIPPING
#endif // ATOM_PROFILERTRACE_ENABLED

#if	ATOM_PROFILERTRACE_ENABLED
    #define ATOM_MIXER_TRACE_CPUPROFILER_EVENT_SCOPE(Name) TRACE_CPUPROFILER_EVENT_SCOPE(Name)
	CRIWARECORE_API UE_TRACE_CHANNEL_EXTERN(AtomChannel);
	CRIWARECORE_API UE_TRACE_CHANNEL_EXTERN(AtomMixerChannel);
#else
    #if CPUPROFILERTRACE_ENABLED
        #define ATOM_MIXER_TRACE_CPUPROFILER_EVENT_SCOPE(Name) TRACE_CPUPROFILER_EVENT_SCOPE(Name)
    #else // !CPUPROFILERTRACE_ENABLED
        #define ATOM_MIXER_TRACE_CPUPROFILER_EVENT_SCOPE(Name)
    #endif
#endif

// Atom Insights Event Log in-built event types
// actual event list is in AtomMixerSourceManager.cpp
namespace Atom::Trace::EventLog::ID
{
	// Active Sound : Playing Audio
	extern CRIWARECORE_API const FString SoundStart;
	extern CRIWARECORE_API const FString SoundStop;

	// Virtualization
	extern CRIWARECORE_API const FString SoundVirtualized;
	extern CRIWARECORE_API const FString SoundRealized;

	// Triggers
	extern CRIWARECORE_API const FString PlayRequestSoundHandle;
	extern CRIWARECORE_API const FString StopRequestedSoundHandle;

	extern CRIWARECORE_API const FString PlayRequestAtomComponent;
	extern CRIWARECORE_API const FString StopRequestAtomComponent;

	extern CRIWARECORE_API const FString PlayRequestOneShot;
	extern CRIWARECORE_API const FString PlayRequestSoundAtLocation;
	extern CRIWARECORE_API const FString PlayRequestSound2D;
	extern CRIWARECORE_API const FString PlayRequestSlateSound;

	// Active Sound : Playing Audio Failures
	extern CRIWARECORE_API const FString PlayFailedNotPlayable;
	extern CRIWARECORE_API const FString PlayFailedOutOfRange;
	extern CRIWARECORE_API const FString PlayFailedDebugFiltered;
	extern CRIWARECORE_API const FString PlayFailedConcurrency;

	extern CRIWARECORE_API const FString StopRequestActiveSound;
	extern CRIWARECORE_API const FString StopRequestSoundsUsingResource;
	extern CRIWARECORE_API const FString StopRequestConcurrency;

	extern CRIWARECORE_API const FString PauseSoundRequested;
	extern CRIWARECORE_API const FString ResumeSoundRequested;

	extern CRIWARECORE_API const FString StopAllRequested;
	extern CRIWARECORE_API const FString FlushAtomRuntimeRequested;
}
