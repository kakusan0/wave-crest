// Phase 21d: runs CrewMath::ParseQuick (the set phrases the game tries before the AI) on one UTF-8 line per order from
// stdin and prints one JSON line per order in the AI's form ([] = not wholly set phrases, the game asks the AI).
// Build (VS developer prompt): cl /EHsc /std:c++17 /utf-8 /I ..\..\..\..\Source\MyProject parse_quick_cli.cpp
#include "CrewMath.h"
#include <cstdio>
#include <iostream>
#include <string>
#include <windows.h>

using namespace CrewMath;

static std::wstring Widen(const std::string& S)
{
	std::wstring W(S.size() + 1, L'\0');
	const int N = MultiByteToWideChar(CP_UTF8, 0, S.data(), int(S.size()), W.data(), int(W.size()));
	W.resize(N);
	return W;
}

int main()
{
	std::string Line;
	while (std::getline(std::cin, Line))
	{
		if (!Line.empty() && Line.back() == '\r')
		{
			Line.pop_back();
		}
		FCmd C[8];
		bool bWhole = false;
		const int N0 = ParseQuick(Widen(Line).c_str(), C, 8, &bWhole);
		const int N = bWhole ? N0 : 0;   // as in the game with the AI running: partly understood goes to the AI
		std::printf("[");
		for (int I = 0; I < N; ++I)
		{
			const FCmd& X = C[I];
			std::printf(I ? "," : "");
			switch (X.Type)
			{
			case ECmd::Engine: std::printf("{\"type\":\"engine\",\"order\":%d}", int(X.Value)); break;
			case ECmd::Rudder: std::printf("{\"type\":\"rudder\",\"deg\":%g}", X.Value); break;
			case ECmd::Heading:
				if (X.Value < 0.f) { std::printf("{\"type\":\"heading\"}"); }
				else { std::printf("{\"type\":\"heading\",\"deg\":%g,\"turn\":\"%s\"}", X.Value, X.Turn > 0 ? "right" : (X.Turn < 0 ? "left" : "none")); }
				break;
			case ECmd::Depth: std::printf("{\"type\":\"depth\",\"m\":%g}", X.Value); break;
			case ECmd::EmergencyBlow: std::printf("{\"type\":\"emergency_blow\"}"); break;
			case ECmd::Sonar: std::printf("{\"type\":\"sonar\",\"mode\":\"%s\"}", X.bOn ? "active" : "passive"); break;
			case ECmd::Target: std::printf("{\"type\":\"target\",\"contact\":%d}", X.Index + 1); break;
			case ECmd::Fire: std::printf("{\"type\":\"fire\",\"weapon\":\"%s\"}", X.Weapon == EWeapon::Missile ? "missile" : (X.Weapon == EWeapon::Mine ? "mine" : "torpedo")); break;
			case ECmd::Decoy: std::printf("{\"type\":\"decoy\"}"); break;
			case ECmd::Report: std::printf("{\"type\":\"report\"}"); break;
			case ECmd::Cancel: std::printf("{\"type\":\"cancel\"}"); break;
			default: std::printf("{\"type\":\"none\"}"); break;
			}
		}
		std::printf("]\n");
		std::fflush(stdout);
	}
	return 0;
}
