// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintAsyncActionBase.h"
#include "Models/HorizonLeaderboardBoard.h"
#include "Models/HorizonLeaderboardEntry.h"
#include "Models/HorizonLeaderboardPeriod.h"
#include "Models/HorizonLeaderboardRewardClaim.h"
#include "HorizonAsync_Leaderboard.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeaderboardAsyncSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardAsyncFailure, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardBoardsResult, const TArray<FHorizonLeaderboardBoard>&, Boards);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardEntriesResult, const TArray<FHorizonLeaderboardEntry>&, Entries);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardRankResult, const FHorizonLeaderboardEntry&, Entry);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardRewardResult, const FHorizonLeaderboardRewardStatus&, Reward);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardRewardClaimResult, const FHorizonLeaderboardRewardClaim&, Claim);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLeaderboardCodedFailure, const FString&, ErrorCode, const FString&, ErrorMessage);

/**
 * Async Blueprint node: Submit a leaderboard score.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardSubmit : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncSuccess OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncFailure OnFailure;

	/**
	 * Submit a score to the leaderboard.
	 * Metadata is deprecated and ignored: the server has no score metadata and the SDK
	 * never sends it. Leave it empty; the pin is removed in the next major version.
	 */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Submit Leaderboard Score", AdvancedDisplay = "BoardKey"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardSubmit* SubmitScore(const UObject* WorldContextObject, int64 Score, const FString& Metadata, const FString& BoardKey);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	int64 ScoreValue;
	FString MetadataStr;
	FString BoardKeyStr;

	void HandleResult(bool bSuccess, const FString& ErrorMessage);
};

// ============================================================

/**
 * Async Blueprint node: Get top leaderboard entries.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardGetTop : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardEntriesResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncFailure OnFailure;

	/**
	 * Get the top N leaderboard entries. Period (TASK-1168) needs a BoardKey for Previous;
	 * OnFailure then carries "NO_PREVIOUS_PERIOD" when the board has no ended period.
	 */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Get Top Scores", AdvancedDisplay = "BoardKey,Period"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardGetTop* GetTopScores(const UObject* WorldContextObject, int32 Limit, bool bUseCache, const FString& BoardKey,
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	int32 LimitValue;
	bool bCache;
	FString BoardKeyStr;
	EHorizonLeaderboardPeriod PeriodValue = EHorizonLeaderboardPeriod::Current;

	void HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow& Period, const FString& ErrorCode);
};

// ============================================================

/**
 * Async Blueprint node: Get the current user's rank.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardGetRank : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardRankResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncFailure OnFailure;

	/** Get the current user's leaderboard rank, optionally in the previous period (TASK-1168). */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Get Leaderboard Rank", AdvancedDisplay = "BoardKey,Period"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardGetRank* GetRank(const UObject* WorldContextObject, bool bUseCache, const FString& BoardKey,
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	bool bCache;
	FString BoardKeyStr;
	EHorizonLeaderboardPeriod PeriodValue = EHorizonLeaderboardPeriod::Current;

	void HandleResult(bool bSuccess, const FHorizonLeaderboardEntry& Entry, const FHorizonLeaderboardPeriodWindow& Period, const FString& ErrorCode);
};

// ============================================================

/**
 * Async Blueprint node: Get leaderboard entries around the current user.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardGetAround : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardEntriesResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncFailure OnFailure;

	/** Get leaderboard entries surrounding the current user, optionally in the previous period (TASK-1168). */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Get Around Scores", AdvancedDisplay = "BoardKey,Period"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardGetAround* GetAroundScores(const UObject* WorldContextObject, int32 Range, bool bUseCache, const FString& BoardKey,
		EHorizonLeaderboardPeriod Period = EHorizonLeaderboardPeriod::Current);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	int32 RangeValue;
	bool bCache;
	FString BoardKeyStr;
	EHorizonLeaderboardPeriod PeriodValue = EHorizonLeaderboardPeriod::Current;

	void HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow& Period, const FString& ErrorCode);
};

// ============================================================

/**
 * Async Blueprint node: List available leaderboard boards.
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardListBoards : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardBoardsResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardAsyncFailure OnFailure;

	/** List available leaderboard boards. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "List Leaderboard Boards"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardListBoards* ListBoards(const UObject* WorldContextObject);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;

	void HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardBoard>& Boards);
};

// ============================================================

/**
 * Async Blueprint node: reward of the previous scoring period for the signed-in player (TASK-1168).
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardGetReward : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardRewardResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardCodedFailure OnFailure;

	/** Status NONE, PENDING (FinalAt), AVAILABLE (ClaimableUntil) or CLAIMED (ClaimedAt), with rank and values. Enable Community for the independent contributor bonus. */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Get Leaderboard Reward"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardGetReward* GetReward(const UObject* WorldContextObject, const FString& BoardKey, bool bCommunity = false);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	FString BoardKeyStr;
	bool bCommunityReward = false;

	void HandleResult(bool bSuccess, const FHorizonLeaderboardRewardStatus& Reward, const FString& ErrorCode, const FString& ErrorMessage);
};

// ============================================================

/**
 * Async Blueprint node: claim the reward of the previous scoring period (TASK-1168).
 */
UCLASS()
class HORIZONSDK_API UHorizonAsync_LeaderboardClaimReward : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardRewardClaimResult OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FOnLeaderboardCodedFailure OnFailure;

	/**
	 * Enable Community to claim the contributor bonus. The server decides amounts. bAlreadyClaimed on the result
	 * means an earlier claim credited it. OnFailure codes: NO_REWARD, REWARD_NOT_FINAL,
	 * REWARD_CONFLICT (send again), RATE_LIMITED, SESSION_REQUIRED, BOARD_KEY_REQUIRED.
	 */
	UFUNCTION(BlueprintCallable, meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Claim Leaderboard Reward"), Category = "horizOn|Leaderboard")
	static UHorizonAsync_LeaderboardClaimReward* ClaimReward(const UObject* WorldContextObject, const FString& BoardKey, bool bCommunity = false);

	virtual void Activate() override;

private:
	TWeakObjectPtr<const UObject> WorldContext;
	FString BoardKeyStr;
	bool bCommunityReward = false;

	void HandleResult(bool bSuccess, const FHorizonLeaderboardRewardClaim& Claim, const FString& ErrorCode, const FString& ErrorMessage);
};
