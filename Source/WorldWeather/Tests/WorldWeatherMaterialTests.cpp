// Copyright Daniel Raquel. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionCustomOutput.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITORONLY_DATA

// ---------------------------------------------------------------------------
// The weather's three materials as saved hold only the graphs the parent's Scripts/configure_weather.py builds (G356).
// The script rebuilds each graph whole on every run. It emptied a graph with
// UMaterialEditingLibrary::DeleteAllMaterialExpressions, whose loop runs over the material's expression array while
// each delete removes from it, so it skips nodes: every run left part of the previous graph in the asset (7 of
// M_WeatherPrecipitation's 22 expressions, 4 of M_WeatherLens's 11, 2 of M_WeatherLightning's 7 reached no output).
// Unconnected nodes compile into nothing, so nothing drawn was wrong; an audit found nodes the material does not use,
// and every rerun added to them. The counts per class and the Custom nodes' names are the script's (ensure_material,
// ensure_lens_material, ensure_lightning): change both together.
// ---------------------------------------------------------------------------

namespace WorldWeatherMaterialTests
{
	struct FExpectedGraph
	{
		const TCHAR* Path;
		/** What the script builds, by expression class name */
		TMap<FString, int32> Classes;
		/** The Custom nodes' descriptions, one each */
		TArray<FString> Customs;
	};

	/** The expressions reached from the material's outputs (its property inputs and any custom output node) */
	TSet<const UMaterialExpression*> ReachedExpressions(UMaterial* Material)
	{
		TArray<UMaterialExpression*> Todo;
		for (int32 Property = 0; Property < MP_MAX; ++Property)
		{
			const FExpressionInput* Input = Material->GetExpressionInputForProperty(static_cast<EMaterialProperty>(Property));
			if (Input && Input->Expression)
			{
				Todo.Add(Input->Expression);
			}
		}
		for (UMaterialExpression* Expression : Material->GetExpressions())
		{
			if (Expression && Expression->IsA<UMaterialExpressionCustomOutput>())
			{
				Todo.Add(Expression);
			}
		}
		TSet<const UMaterialExpression*> Reached;
		while (Todo.Num() > 0)
		{
			UMaterialExpression* Expression = Todo.Pop();
			if (!Expression || Reached.Contains(Expression))
			{
				continue;
			}
			Reached.Add(Expression);
			for (FExpressionInputIterator It{Expression}; It; ++It)
			{
				if (It->Expression)
				{
					Todo.Add(It->Expression);
				}
			}
		}
		return Reached;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldWeatherMaterialGraphsTest, "WorldWeather.Materials.HoldOnlyTheirGraphs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FWorldWeatherMaterialGraphsTest::RunTest(const FString& Parameters)
{
	using namespace WorldWeatherMaterialTests;

	const TArray<FExpectedGraph> Graphs = {
		// The rain and snow sprites: a streak, the particle colour, the occlusion under the captured depth, the rate's fade
		{TEXT("/WorldWeatherPlugin/M_WeatherPrecipitation.M_WeatherPrecipitation"),
			{
				{TEXT("MaterialExpressionParticleColor"), 1},
				{TEXT("MaterialExpressionTextureCoordinate"), 1},
				{TEXT("MaterialExpressionWorldPosition"), 1},
				{TEXT("MaterialExpressionTextureObject"), 1},			// RT_WeatherOcclusion
				{TEXT("MaterialExpressionCollectionParameter"), 5},	// OcclusionOrigin, U, V, Forward, LocalPrecipitation
				{TEXT("MaterialExpressionCustom"), 3},
				{TEXT("MaterialExpressionMultiply"), 3},
			},
			{TEXT("Streak"), TEXT("Occlude"), TEXT("Fade")}},
		// The lens: drops, frost and a wet darkening over the scene, one Custom node
		{TEXT("/WorldWeatherPlugin/M_WeatherLens.M_WeatherLens"),
			{
				{TEXT("MaterialExpressionScreenPosition"), 1},
				{TEXT("MaterialExpressionTime"), 1},
				{TEXT("MaterialExpressionScalarParameter"), 3},		// Drops, Frost, Wet
				{TEXT("MaterialExpressionSceneTexture"), 1},
				{TEXT("MaterialExpressionCustom"), 1},
			},
			{TEXT("WeatherLens")}},
		// The bolt's ribbon: its glow and its jag
		{TEXT("/WorldWeatherPlugin/M_WeatherLightning.M_WeatherLightning"),
			{
				{TEXT("MaterialExpressionVertexColor"), 1},
				{TEXT("MaterialExpressionTextureCoordinate"), 1},
				{TEXT("MaterialExpressionTime"), 1},
				{TEXT("MaterialExpressionCustom"), 2},
			},
			{TEXT("BoltGlow"), TEXT("BoltJag")}},
	};

	for (const FExpectedGraph& Graph : Graphs)
	{
		UMaterial* Material = LoadObject<UMaterial>(nullptr, Graph.Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Graph.Path), Material))
		{
			continue;
		}
		const FString Name = Material->GetName();

		int32 ExpectedTotal = 0;
		for (const TPair<FString, int32>& Pair : Graph.Classes)
		{
			ExpectedTotal += Pair.Value;
		}

		const TSet<const UMaterialExpression*> Reached = ReachedExpressions(Material);
		TMap<FString, int32> Found;
		TArray<FString> Customs;
		for (const UMaterialExpression* Expression : Material->GetExpressions())
		{
			if (!Expression)
			{
				continue;
			}
			Found.FindOrAdd(Expression->GetClass()->GetName())++;
			if (const UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(Expression))
			{
				Customs.Add(Custom->Description);
			}
			TestTrue(FString::Printf(TEXT("%s: %s (%s) reaches an output"), *Name, *Expression->GetName(),
				*Expression->GetClass()->GetName()), Reached.Contains(Expression));
		}

		TestEqual(FString::Printf(TEXT("%s: the expression count is the script's"), *Name), Material->GetExpressions().Num(), ExpectedTotal);
		for (const TPair<FString, int32>& Pair : Found)
		{
			TestEqual(FString::Printf(TEXT("%s: %s nodes"), *Name, *Pair.Key), Pair.Value, Graph.Classes.FindRef(Pair.Key));
		}
		for (const TPair<FString, int32>& Pair : Graph.Classes)
		{
			TestEqual(FString::Printf(TEXT("%s: %s nodes, as the script builds them"), *Name, *Pair.Key), Found.FindRef(Pair.Key), Pair.Value);
		}
		Customs.Sort();
		TArray<FString> ExpectedCustoms = Graph.Customs;
		ExpectedCustoms.Sort();
		TestEqual(FString::Printf(TEXT("%s: the Custom nodes are %s"), *Name, *FString::Join(ExpectedCustoms, TEXT(", "))),
			FString::Join(Customs, TEXT(", ")), FString::Join(ExpectedCustoms, TEXT(", ")));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITORONLY_DATA
