// Phase 22: the F-35B STOVL conversion sequence as pure maths (no engine, unit-tested in
// SourceArt/Tools/phase22/tests/test_jet_stovl.cpp). Used by UJetStovlRigComponent (JetStovlRig.cpp).
// One float STOVL_Blend 0..1 drives every group; each group has its own window of the blend with an
// ease-in-out (smoothstep) inside, and the windows overlap. 1 -> 0 runs the same curves backwards.
// Table and reasons: Prompts/Phase22/stovl_blend.md
#pragma once

namespace JetStovlMath
{
	enum class EGroup : unsigned char
	{
		Other,      // unknown group: follows STOVL_Blend linearly (the old behaviour)
		FanDoor,    // lift fan upper door
		FanLow,     // lift fan lower doors / vane box louvres
		Nozzle,     // 3BSM segments (parent-child chain)
		RollPost,   // roll post doors
		AuxInlet,   // auxiliary inlet doors
		Gear,       // landing gear legs (1 = up)
		GearDoor,   // landing gear doors (open while the legs move)
		Bay,        // weapon bay doors
		Canopy,     // canopy
	};

	/** a window of the 0..1 driver in which a group moves 0 -> 1 */
	struct FWindow
	{
		float Start;
		float End;
	};

	// STOVL_Blend windows (0 = conventional flight, 1 = lift system open, nozzle down)
	constexpr FWindow FanDoorWin = { 0.00f, 0.35f };
	constexpr FWindow FanLowWin = { 0.10f, 0.40f };
	constexpr FWindow NozzleWin = { 0.25f, 0.75f };
	constexpr FWindow RollPostWin = { 0.55f, 0.85f };
	constexpr FWindow AuxInletWin = { 0.75f, 1.00f };

	// GearUp windows when gear doors exist (0 = down, 1 = up): doors open, legs swing up, doors close
	constexpr FWindow GearDoorOpenWin = { 0.00f, 0.25f };
	constexpr FWindow GearLegWin = { 0.20f, 0.80f };
	constexpr FWindow GearDoorCloseWin = { 0.75f, 1.00f };

	// 3BSM: the JSON chain sums to NozzleFullDeg; STOVL_Blend takes it to NozzleMainDeg, NozzleExtra adds the rest
	constexpr float NozzleFullDeg = 95.f;
	constexpr float NozzleMainDeg = 90.f;
	constexpr float NozzleMaxRateDegS = 95.f / 2.5f;   // the real 3BSM: 95 deg in 2.5 s

	// a full 0 <-> 1 conversion with SetStovlTarget's default (see the md: about 9 s)
	constexpr float DefaultConversionS = 9.f;
	// gear and canopy/bay helpers (game assumptions)
	constexpr float DefaultGearS = 6.f;

	inline float Clamp01(float V)
	{
		return V < 0.f ? 0.f : (V > 1.f ? 1.f : V);
	}

	/** smoothstep ease-in-out: 0 -> 1, zero slope at both ends, peak slope 1.5 */
	inline float Ease(float T)
	{
		T = Clamp01(T);
		return T * T * (3.f - 2.f * T);
	}

	/** how far the window is through (eased) for a driver value */
	inline float WindowWeight(float Driver, FWindow W)
	{
		if (W.End <= W.Start)
		{
			return Driver >= W.End ? 1.f : 0.f;
		}
		return Ease((Driver - W.Start) / (W.End - W.Start));
	}

	/** nozzle weight 0..1 of the JSON full rotation (NozzleFullDeg): 90 deg from the blend, the last 5 from Extra */
	inline float NozzleWeight(float Blend, float Extra)
	{
		const float Main = WindowWeight(Clamp01(Blend), NozzleWin);
		return Main * (NozzleMainDeg + (NozzleFullDeg - NozzleMainDeg) * Clamp01(Extra)) / NozzleFullDeg;
	}

	/** nozzle angle in degrees (for the flight model / HUD) */
	inline float NozzleDeg(float Blend, float Extra)
	{
		return NozzleWeight(Blend, Extra) * NozzleFullDeg;
	}

	/** gear legs weight (1 = up) */
	inline float GearLegWeight(float GearUp, bool bHasDoors)
	{
		return bHasDoors ? WindowWeight(Clamp01(GearUp), GearLegWin) : Ease(GearUp);
	}

	/** gear doors weight (1 = open): open before the legs move, closed again at both ends */
	inline float GearDoorWeight(float GearUp)
	{
		const float G = Clamp01(GearUp);
		return WindowWeight(G, GearDoorOpenWin) * (1.f - WindowWeight(G, GearDoorCloseWin));
	}

	/** weight 0..1 of a group for the current drivers */
	inline float GroupWeight(EGroup Group, float Blend, float NozzleExtra, float GearUp, float BayOpen, float CanopyOpen, bool bHasGearDoors)
	{
		const float B = Clamp01(Blend);
		switch (Group)
		{
		case EGroup::FanDoor: return WindowWeight(B, FanDoorWin);
		case EGroup::FanLow: return WindowWeight(B, FanLowWin);
		case EGroup::Nozzle: return NozzleWeight(B, NozzleExtra);
		case EGroup::RollPost: return WindowWeight(B, RollPostWin);
		case EGroup::AuxInlet: return WindowWeight(B, AuxInletWin);
		case EGroup::Gear: return GearLegWeight(GearUp, bHasGearDoors);
		case EGroup::GearDoor: return GearDoorWeight(GearUp);
		case EGroup::Bay: return Ease(BayOpen);
		case EGroup::Canopy: return Ease(CanopyOpen);
		default: return B;
		}
	}

	/** group from its JSON name (exact, case-sensitive like the JSON) */
	inline EGroup GroupFromName(const char* N)
	{
		struct FPair { const char* Name; EGroup G; };
		static const FPair Pairs[] = {
			{ "FanDoor", EGroup::FanDoor }, { "FanLow", EGroup::FanLow }, { "Nozzle", EGroup::Nozzle },
			{ "RollPost", EGroup::RollPost }, { "AuxInlet", EGroup::AuxInlet }, { "Gear", EGroup::Gear },
			{ "GearDoor", EGroup::GearDoor }, { "Bay", EGroup::Bay }, { "Canopy", EGroup::Canopy },
		};
		if (!N)
		{
			return EGroup::Other;
		}
		for (const FPair& P : Pairs)
		{
			const char* A = P.Name;
			const char* B = N;
			while (*A && *A == *B) { ++A; ++B; }
			if (*A == 0 && *B == 0)
			{
				return P.G;
			}
		}
		return EGroup::Other;
	}

	/** moves Current toward Target at a constant speed: a full 0 <-> 1 takes FullSeconds */
	inline float StepToward(float Current, float Target, float FullSeconds, float Dt)
	{
		if (FullSeconds <= 0.f)
		{
			return Target;
		}
		const float Step = Dt / FullSeconds;
		if (Current < Target)
		{
			return Current + Step >= Target ? Target : Current + Step;
		}
		return Current - Step <= Target ? Target : Current - Step;
	}
}
