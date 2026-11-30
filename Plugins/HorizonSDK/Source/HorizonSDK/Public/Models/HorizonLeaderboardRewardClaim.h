// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Models/HorizonLeaderboardPeriod.h"
#include "Models/HorizonPlayerValues.h"
#include "HorizonLeaderboardRewardClaim.generated.h"

/** Result of UHorizonLeaderboardManager::ClaimReward (TASK-1168). */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardRewardClaim
{
	GENERATED_BODY()

	/** The reward after the claim (status CLAIMED). */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardRewardStatus Reward;

	/** True when an earlier claim already credited the reward: this claim credited nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bAlreadyClaimed = false;

	/** The player's server balances after the claim (also adopted by the PlayerValues manager). */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonPlayerValuesState PlayerValues;

	/**
	 * True when the PlayerValues manager adopted PlayerValues. False when the local player values
	 * changed while the claim was in flight (other player, newer state): the reward is still
	 * credited, reload the player values. Set by the SDK, not sent by the server.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bPlayerValuesApplied = false;
};
