p = r"C:\UnrealProjects\MyProject\Source\MyProject\ShipWaveMotionComponent.cpp"
t = open(p, encoding="utf-8-sig").read()
i = t.index("	TArray<FHitResult> Hits;")
j = t.index("	return 20000.f;", i)
new = '''	// Step down through anything that is not seabed geometry (water collision, volumes, things we start inside).
	FHitResult Hit;
	for (int32 Try = 0; W && Try < 6; ++Try)
	{
		if (!W->LineTraceSingleByChannel(Hit, FVector(World.X, World.Y, Surface - 50.f), FVector(World.X, World.Y, Surface - 20000.f), ECC_WorldStatic, Q))
		{
			break;
		}
		const AActor* A = Hit.GetActor();
		if (A && !A->IsA<AWaterBody>() && !Hit.bStartPenetrating && Cast<UStaticMeshComponent>(Hit.GetComponent()))
		{
			return FMath::Max(Surface - float(Hit.ImpactPoint.Z), 0.f);
		}
		Q.AddIgnoredComponent(Hit.GetComponent());
	}
'''
t = t[:i] + new + t[j:]
open(p, "w", encoding="utf-8").write(t)
print("ok")
