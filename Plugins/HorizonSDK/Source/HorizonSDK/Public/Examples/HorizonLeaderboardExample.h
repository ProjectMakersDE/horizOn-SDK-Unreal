// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonLeaderboardExample.generated.h"

/**
 * Minimal example: horizOn Leaderboards.
 *
 * What it does: connects, signs up anonymously (scores need a signed-in user),
 * submits a score, then fetches the top 5 entries and logs them.
 *
 * Where to set the API key: Project Settings > Plugins > horizOn SDK > API Key.
 * Drop this actor into a level and press Play to run the flow.
 *
 * Expected log output (channel LogTemp):
 *   [LeaderboardExample] Connected. Signing in...
 *   [LeaderboardExample] Score submitted. Fetching top 5...
 *   [LeaderboardExample] #1 <name> <score> ...
 *
 * Scoring periods and rank rewards (TASK-1168): set PeriodBoardKey to the key of a board
 * with a weekly or monthly schedule. The example then reads the top 3 of the previous
 * period and claims the player's reward of that period when it is AVAILABLE.
 */
UCLASS()
class HORIZONSDK_API AHorizonLeaderboardExample : public AActor
{
	GENERATED_BODY()

public:
	AHorizonLeaderboardExample();

	/** Key of a board with a scoring period; empty skips the period and reward part. */
	UPROPERTY(EditAnywhere, Category = "horizOn|Example")
	FString PeriodBoardKey;

	/** Select the contributor bonus instead of the rank reward. */
	UPROPERTY(EditAnywhere, Category = "horizOn|Example")
	bool bCommunityReward = false;

protected:
	virtual void BeginPlay() override;

private:
	/** Bound to UHorizonSubsystem::OnConnected; runs the feature flow. */
	UFUNCTION()
	void HandleConnected();

	/** Bound to UHorizonSubsystem::OnConnectionFailed. */
	UFUNCTION()
	void HandleConnectionFailed(const FString& ErrorMessage);

	/** Previous period top 3, then the reward of that period (claimed when AVAILABLE). */
	static void RunPeriodFlow(class UHorizonLeaderboardManager* Leaderboard, const FString& BoardKey, bool bCommunity);
};
