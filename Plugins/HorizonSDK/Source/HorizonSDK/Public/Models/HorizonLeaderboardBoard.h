// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Models/HorizonLeaderboardPeriod.h"
#include "HorizonLeaderboardBoard.generated.h"

class FJsonObject;

USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardBoard
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString ApiKeyId;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Key;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString SortOrder;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bIsActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 ScoreCount = 0;

	/**
	 * True when the board accepts validated runs only (Validated Actions, TASK-883):
	 * SubmitScore is rejected with VALIDATED_SUBMIT_REQUIRED, use
	 * ValidatedActions->SubmitValidated instead.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bValidatedOnly = false;

	/**
	 * Scoring period schedule and reward tiers (TASK-1168). Period.bPresent is false for
	 * boards that never had a schedule.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardBoardPeriod Period;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString CreatedAt;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString UpdatedAt;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString ScoreMode = TEXT("BEST");

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardPeriodResult PreviousResult;

	static FHorizonLeaderboardBoard FromJson(const TSharedPtr<FJsonObject>& JsonObject);
};
