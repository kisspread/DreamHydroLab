// Waterfall trajectories adapted from WateryJS src/plunge.js (3218d93), MIT.
// Copyright (c) 2026 Max Liebscher and WateryJS contributors. See ThirdParty/WateryJS/LICENSE.

#pragma once

#include "CoreMinimal.h"

/** The four upstream hydrographs used by WateryJS. */
enum class EHydroWaterfallFlow : uint8
{
	Low,
	Normal,
	High,
	Cycle
};

/** A station across the sill. Local X is downstream, Y is across, Z is height. Distances in metres. */
struct DREAMHYDRO_API FHydroWaterfallLip
{
	FVector Position = FVector::ZeroVector;
	double Lateral = 0.0;
	double Ledge = 0.0;
};

/** Instantaneous conditions at the lip. Discharge is per metre of spillway, in m²/s. */
struct DREAMHYDRO_API FHydroWaterfallRelease
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	double Head = 0.0;
	double Discharge = 0.0;
	double Energy = 0.0;
	double Duration = 0.0;
	double Churn = 0.0;
};

/** A jet sample. WetMargin is signed, so a renderer may clip the torn sheet before shading. */
struct DREAMHYDRO_API FHydroWaterfallSample
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	double Age = 0.0;
	double Discharge = 0.0;
	double Energy = 0.0;
	double Thickness = 0.0;
	double Coverage = 0.0;
	double Air = 0.0;
	double WetMargin = 0.0;
};

/**
 * Renderer-independent free spillway. Sample locations in local metres, velocities in m/s.
 * Cache one lip per column, compute Impact once per column per frame, then call Sheet
 * with a fraction of that arrival age. The release time differs at each vertex.
 */
class DREAMHYDRO_API FHydroWaterfall
{
public:
	FHydroWaterfall(double InWidth = 4.1, double InStage = 0.89, double InLevel = 0.0, double InRelief = 1.0,
		EHydroWaterfallFlow InFlow = EHydroWaterfallFlow::Normal, uint32 Seed = 6138);
	double GetWidth() const { return Width; }
	double Head(double Seconds) const;
	FHydroWaterfallLip LipAt(double Y) const;
	FHydroWaterfallRelease Release(const FHydroWaterfallLip& Lip, double Seconds) const;
	static FHydroWaterfallSample Flight(const FHydroWaterfallRelease& Source, double Age);
	FHydroWaterfallSample Impact(const FHydroWaterfallLip& Lip, double Seconds) const;
	FHydroWaterfallSample Sheet(const FHydroWaterfallLip& Lip, double Seconds, double ArrivalAge, double Fraction) const;
	FHydroWaterfallSample Approach(const FHydroWaterfallLip& Lip, double Seconds, double DistanceUpstream) const;

private:
	double Width;
	double Stage;
	double Level;
	double Relief;
	EHydroWaterfallFlow Flow;
	TArray<float> Lattice;
	double Noise(double X, double Y) const;
};
