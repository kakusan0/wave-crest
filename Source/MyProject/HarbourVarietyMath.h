#pragma once

#include <cmath>
#include <cstdint>

namespace HarbourVarietyMath
{
	enum class EHarbourStyle : uint8_t
	{
		Metropolis = 0,     // 国際ハブ港
		Tropical = 1,       // 南国リゾート港
		Nordic = 2,         // 北欧フィヨルド港
		Mediterranean = 3,  // 地中海丘陵港
		Industrial = 4,     // 工業・海峡港
		Count = 5
	};

	struct FVec2
	{
		double X = 0.0; // Unreal world metres (+X = north)
		double Y = 0.0; // Unreal world metres (+Y = east)
	};

	struct FHarbourLayoutSpec
	{
		EHarbourStyle Style = EHarbourStyle::Metropolis;
		const char* CodeName = "Metropolis";
		FVec2 ArrivalStartM = { 300.0, 0.0 };
		double ArrivalYawDeg = 0.0;
		FVec2 GatesM[3] = { { 800.0, 0.0 }, { 1700.0, 400.0 }, { 2400.0, 1100.0 } };
		FVec2 BerthM = { 3000.0, 1500.0 };
		double BerthHeadingDeg = 0.0;  // 0 (+X) or 180 (-X) so QuayB bank-suction stays exact
		double QuayFaceYM = 1520.0;    // 20 m from BerthM.Y (half-beam 18 m + 2 m fender)
		double QuayHalfLenM = 200.0;
		int QuaySideSign = 1;          // +1 = quay is on ship's starboard side, -1 = port side
		double GateHalfWidthM = 150.0;
	};

	/** Deterministically map a real port's (Id, Lat, Lon, Rank) to one of the 5 fictional harbour styles.
	 *  In Natural Earth ports.csv, smaller scalerank (<= 3) denotes the largest international hub ports. */
	inline EHarbourStyle ClassifyPortStyle(int32_t PortId, double Lat, double Lon, int32_t Rank)
	{
		const double AbsLat = std::fabs(Lat);
		if (Rank > 0 && Rank <= 3)
		{
			return EHarbourStyle::Metropolis;
		}
		if (AbsLat >= 52.0)
		{
			return EHarbourStyle::Nordic;
		}
		if (AbsLat < 25.0)
		{
			return EHarbourStyle::Tropical;
		}
		// Mid-latitude ports: deterministic mix of Mediterranean and Industrial
		const uint32_t H = static_cast<uint32_t>(PortId * 2654435761u) ^
			static_cast<uint32_t>(std::llround((Lon + 180.0) * 10.0) * 40503u);
		return (H & 1u) == 0u ? EHarbourStyle::Mediterranean : EHarbourStyle::Industrial;
	}

	inline FHarbourLayoutSpec GetHarbourLayout(EHarbourStyle Style)
	{
		FHarbourLayoutSpec L;
		L.Style = Style;
		L.QuayHalfLenM = 200.0;
		L.GateHalfWidthM = 150.0;
		switch (Style)
		{
		case EHarbourStyle::Metropolis:
			L.CodeName = "Metropolis";
			L.ArrivalStartM = { 300.0, 0.0 };
			L.ArrivalYawDeg = 0.0;
			L.GatesM[0] = { 800.0, 0.0 };
			L.GatesM[1] = { 1700.0, 400.0 };
			L.GatesM[2] = { 2400.0, 1100.0 };
			L.BerthM = { 3000.0, 1500.0 };
			L.BerthHeadingDeg = 0.0;
			L.QuayFaceYM = 1520.0;
			L.QuaySideSign = 1; // starboard (+Y when heading 0)
			break;
		case EHarbourStyle::Tropical:
			L.CodeName = "Tropical";
			L.ArrivalStartM = { 300.0, 800.0 };
			L.ArrivalYawDeg = -18.0;
			L.GatesM[0] = { 900.0, 500.0 };
			L.GatesM[1] = { 1750.0, 100.0 };
			L.GatesM[2] = { 2450.0, -350.0 };
			L.BerthM = { 3050.0, -550.0 };
			L.BerthHeadingDeg = 0.0;
			L.QuayFaceYM = -570.0;
			L.QuaySideSign = -1; // port (-Y when heading 0)
			break;
		case EHarbourStyle::Nordic:
			L.CodeName = "Nordic";
			L.ArrivalStartM = { 200.0, 450.0 };
			L.ArrivalYawDeg = 0.0;
			L.GatesM[0] = { 950.0, 450.0 };
			L.GatesM[1] = { 1850.0, 500.0 };
			L.GatesM[2] = { 2550.0, 550.0 };
			L.BerthM = { 3150.0, 550.0 };
			L.BerthHeadingDeg = 0.0;
			L.QuayFaceYM = 570.0;
			L.QuaySideSign = 1; // starboard (+Y when heading 0)
			L.GateHalfWidthM = 125.0; // narrower fjord channel
			break;
		case EHarbourStyle::Mediterranean:
			L.CodeName = "Mediterranean";
			L.ArrivalStartM = { 350.0, -400.0 };
			L.ArrivalYawDeg = 18.0;
			L.GatesM[0] = { 1000.0, -100.0 };
			L.GatesM[1] = { 1850.0, 350.0 };
			L.GatesM[2] = { 2550.0, 750.0 };
			L.BerthM = { 3100.0, 950.0 };
			L.BerthHeadingDeg = 0.0;
			L.QuayFaceYM = 930.0;
			L.QuaySideSign = -1; // port (-Y when heading 0)
			break;
		case EHarbourStyle::Industrial:
		default:
			L.Style = EHarbourStyle::Industrial;
			L.CodeName = "Industrial";
			L.ArrivalStartM = { 3750.0, 200.0 };
			L.ArrivalYawDeg = 180.0;
			L.GatesM[0] = { 3150.0, 200.0 };
			L.GatesM[1] = { 2300.0, 550.0 };
			L.GatesM[2] = { 1600.0, 950.0 };
			L.BerthM = { 1050.0, 1150.0 };
			L.BerthHeadingDeg = 180.0;
			L.QuayFaceYM = 1130.0;
			L.QuaySideSign = 1; // starboard (-Y when heading 180)
			break;
		}
		return L;
	}

	/** Compute green (port/left) and red (starboard/right) buoy positions perpendicular to the approach leg. */
	inline void ComputeGateBuoyPositions(
		const FVec2& PrevM,
		const FVec2& GateM,
		double HalfWidthM,
		FVec2& OutGreenM,
		FVec2& OutRedM)
	{
		double Dx = GateM.X - PrevM.X;
		double Dy = GateM.Y - PrevM.Y;
		const double Len = std::hypot(Dx, Dy);
		if (Len < 1e-6)
		{
			Dx = 1.0;
			Dy = 0.0;
		}
		else
		{
			Dx /= Len;
			Dy /= Len;
		}
		// In Unreal (+X north, +Y east): right (starboard) of (Dx, Dy) is (-Dy, Dx)
		const double RightX = -Dy;
		const double RightY = Dx;
		OutRedM = { GateM.X + RightX * HalfWidthM, GateM.Y + RightY * HalfWidthM };
		OutGreenM = { GateM.X - RightX * HalfWidthM, GateM.Y - RightY * HalfWidthM };
	}

	/** Verify that QuayFaceYM is on the declared QuaySideSign relative to BerthM and BerthHeadingDeg. */
	inline bool IsQuayOnDeclaredSide(const FHarbourLayoutSpec& L)
	{
		const double Rad = L.BerthHeadingDeg * 3.14159265358979323846 / 180.0;
		// Right (starboard) unit vector Y-component for heading Rad: cos(Rad)
		const double StarboardY = std::cos(Rad);
		const double DeltaY = L.QuayFaceYM - L.BerthM.Y;
		return (DeltaY * StarboardY * double(L.QuaySideSign)) > 0.0;
	}
}
