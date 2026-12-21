// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "HorizonLeaderboardPeriod.generated.h"

class FJsonObject;

/**
 * Which scoring period a board read targets (TASK-1168). Only boards read by key
 * (the V2 paths) know periods; Current sends no query parameter.
 */
UENUM(BlueprintType)
enum class EHorizonLeaderboardPeriod : uint8
{
	/** The running period (or the whole board when it has no schedule). */
	Current UMETA(DisplayName = "Current"),
	/** The period that ended last. 404 NO_PREVIOUS_PERIOD when there is none. */
	Previous UMETA(DisplayName = "Previous")
};

/** State of the reward of the previous period for the signed-in player. */
UENUM(BlueprintType)
enum class EHorizonLeaderboardRewardState : uint8
{
	/** No reward: no previous period, no rank in a reward tier or the reward expired. */
	None UMETA(DisplayName = "None"),
	/** The player ranked in a tier, the standings are not final yet (see FinalAt). */
	Pending UMETA(DisplayName = "Pending"),
	/** Final and claimable until ClaimableUntil. */
	Available UMETA(DisplayName = "Available"),
	/** Already claimed at ClaimedAt. */
	Claimed UMETA(DisplayName = "Claimed"),
	/** A status this SDK version does not know. */
	Unknown UMETA(DisplayName = "Unknown")
};

/**
 * Time window of a scoring period. Times are ISO-8601 UTC instants as the server sends them.
 * An empty Start means "since the schedule began", an empty End means "no end".
 */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardPeriodWindow
{
	GENERATED_BODY()

	/** False when the response carried no period (the board never had a schedule). */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bPresent = false;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Start;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString End;

	/** Previous period only: when its standings become (or became) final. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString FinalAt;

	/** Previous period only: true once the standings are final and rewards claimable. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bStandingsFinal = false;

	/** Parses the object; an invalid object yields bPresent = false. */
	static FHorizonLeaderboardPeriodWindow FromJson(const TSharedPtr<FJsonObject>& JsonObject);

	/** Parses the optional object field `FieldName` of Parent. */
	static FHorizonLeaderboardPeriodWindow FromField(const TSharedPtr<FJsonObject>& Parent, const TCHAR* FieldName);
};

/** One player value of a reward. */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardRewardValue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Key;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 Amount = 0;
};

/** Reward of the ranks From..To (inclusive). */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardRewardTier
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int32 From = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int32 To = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	TArray<FHorizonLeaderboardRewardValue> Values;
};

/**
 * Schedule of a board (FHorizonLeaderboardBoard::Period). bPresent is false for boards
 * that never had a schedule.
 */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardBoardPeriod
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bPresent = false;

	/** "CONTINUOUS", "WEEKLY" or "MONTHLY". */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Type;

	/** WEEKLY: 1..7 (Monday = 1), -1 when not set. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int32 Weekday = -1;

	/** MONTHLY: 1..28, 0 = last day of the month, -1 when not set. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int32 MonthDay = -1;

	/** Hour of the period change, 0..23 UTC, -1 when not set. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int32 Hour = -1;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardPeriodWindow Current;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardPeriodWindow Previous;

	/** Reward tiers of the running period. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	TArray<FHorizonLeaderboardRewardTier> Rewards;

	/** Reward tiers the previous period was played for. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	TArray<FHorizonLeaderboardRewardTier> PreviousRewards;

	/** Reward tiers of the next period, when they change. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	TArray<FHorizonLeaderboardRewardTier> NextRewards;

	/** "SHARED_RANK": equal scores share a rank (1, 1, 3). */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString TieRule;

	static FHorizonLeaderboardBoardPeriod FromJson(const TSharedPtr<FJsonObject>& JsonObject);
};

/** Reward of the previous period for the signed-in player (GetReward, ClaimReward). */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardRewardStatus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	EHorizonLeaderboardRewardState Status = EHorizonLeaderboardRewardState::None;

	/** The status as the server sent it ("NONE", "PENDING", "AVAILABLE", "CLAIMED"). */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString StatusName;

	/** The previous period the reward belongs to. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FHorizonLeaderboardPeriodWindow Period;

	/** Final (or provisional while PENDING) rank of the player, 0 when not sent. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 Rank = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	TArray<FHorizonLeaderboardRewardValue> Values;

	/** PENDING: when the standings become final. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString FinalAt;

	/** AVAILABLE: the reward expires when the following period ends. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString ClaimableUntil;

	/** CLAIMED: when it was claimed. */
	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString ClaimedAt;

	/** False when the object has no `status` string. */
	static bool TryFromJson(const TSharedPtr<FJsonObject>& JsonObject, FHorizonLeaderboardRewardStatus& Out);

	/**
	 * Parses the `reward` and `alreadyClaimed` fields of a claim response. The
	 * `playerValues` field is parsed by the caller (FHorizonPlayerValuesState).
	 */
	static bool TryFromClaimJson(const TSharedPtr<FJsonObject>& JsonObject, FHorizonLeaderboardRewardStatus& OutReward, bool& bOutAlreadyClaimed);
};

/** Settlement of the previous contribution period. A zero next value can be intentional. */
USTRUCT(BlueprintType)
struct HORIZONSDK_API FHorizonLeaderboardPeriodResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bPresent = false;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 StartValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 Total = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 Participants = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	double Average = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 Highest = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 DurationSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString GoalAt;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 ElapsedSeconds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	bool bHasNextValue = false;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	int64 NextValue = 0;

	UPROPERTY(BlueprintReadOnly, Category = "horizOn|Leaderboard")
	FString Error;

	static FHorizonLeaderboardPeriodResult FromJson(const TSharedPtr<FJsonObject>& JsonObject);
};
