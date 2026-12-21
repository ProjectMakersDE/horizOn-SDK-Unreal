// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "AsyncActions/HorizonAsync_Leaderboard.h"
#include "HorizonBlueprintLibrary.h"
#include "HorizonSubsystem.h"
#include "Managers/HorizonLeaderboardManager.h"

// ============================================================
// SubmitScore
// ============================================================

UHorizonAsync_LeaderboardSubmit* UHorizonAsync_LeaderboardSubmit::SubmitScore(
	const UObject* WorldContextObject, int64 Score, const FString& Metadata, const FString& BoardKey)
{
	UHorizonAsync_LeaderboardSubmit* Action = NewObject<UHorizonAsync_LeaderboardSubmit>();
	Action->WorldContext = WorldContextObject;
	Action->ScoreValue = Score;
	Action->MetadataStr = Metadata;
	Action->BoardKeyStr = BoardKey;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardSubmit::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->SubmitScore(
		ScoreValue,
		FOnRequestComplete::CreateUObject(this, &UHorizonAsync_LeaderboardSubmit::HandleResult),
		MetadataStr,
		BoardKeyStr
	);
}

void UHorizonAsync_LeaderboardSubmit::HandleResult(bool bSuccess, const FString& ErrorMessage)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast();
	}
	else
	{
		OnFailure.Broadcast(ErrorMessage);
	}
	SetReadyToDestroy();
}

// ============================================================
// GetTopScores
// ============================================================

UHorizonAsync_LeaderboardGetTop* UHorizonAsync_LeaderboardGetTop::GetTopScores(
	const UObject* WorldContextObject, int32 Limit, bool bUseCache, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	UHorizonAsync_LeaderboardGetTop* Action = NewObject<UHorizonAsync_LeaderboardGetTop>();
	Action->WorldContext = WorldContextObject;
	Action->LimitValue = Limit;
	Action->bCache = bUseCache;
	Action->BoardKeyStr = BoardKey;
	Action->PeriodValue = Period;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardGetTop::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->GetTopForPeriod(
		BoardKeyStr, PeriodValue, LimitValue, bCache,
		FOnLeaderboardPeriodEntriesComplete::CreateUObject(this, &UHorizonAsync_LeaderboardGetTop::HandleResult)
	);
}

void UHorizonAsync_LeaderboardGetTop::HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow& /*Period*/, const FString& ErrorCode)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Entries);
	}
	else
	{
		OnFailure.Broadcast(FString::Printf(TEXT("Failed to retrieve top scores (%s)."), *ErrorCode));
	}
	SetReadyToDestroy();
}

// ============================================================
// GetRank
// ============================================================

UHorizonAsync_LeaderboardGetRank* UHorizonAsync_LeaderboardGetRank::GetRank(
	const UObject* WorldContextObject, bool bUseCache, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	UHorizonAsync_LeaderboardGetRank* Action = NewObject<UHorizonAsync_LeaderboardGetRank>();
	Action->WorldContext = WorldContextObject;
	Action->bCache = bUseCache;
	Action->BoardKeyStr = BoardKey;
	Action->PeriodValue = Period;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardGetRank::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->GetRankForPeriod(
		BoardKeyStr, PeriodValue, bCache,
		FOnLeaderboardPeriodRankComplete::CreateUObject(this, &UHorizonAsync_LeaderboardGetRank::HandleResult)
	);
}

void UHorizonAsync_LeaderboardGetRank::HandleResult(bool bSuccess, const FHorizonLeaderboardEntry& Entry, const FHorizonLeaderboardPeriodWindow& /*Period*/, const FString& ErrorCode)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Entry);
	}
	else
	{
		OnFailure.Broadcast(FString::Printf(TEXT("Failed to retrieve rank (%s)."), *ErrorCode));
	}
	SetReadyToDestroy();
}

// ============================================================
// GetAroundScores
// ============================================================

UHorizonAsync_LeaderboardGetAround* UHorizonAsync_LeaderboardGetAround::GetAroundScores(
	const UObject* WorldContextObject, int32 Range, bool bUseCache, const FString& BoardKey, EHorizonLeaderboardPeriod Period)
{
	UHorizonAsync_LeaderboardGetAround* Action = NewObject<UHorizonAsync_LeaderboardGetAround>();
	Action->WorldContext = WorldContextObject;
	Action->RangeValue = Range;
	Action->bCache = bUseCache;
	Action->BoardKeyStr = BoardKey;
	Action->PeriodValue = Period;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardGetAround::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->GetAroundForPeriod(
		BoardKeyStr, PeriodValue, RangeValue, bCache,
		FOnLeaderboardPeriodEntriesComplete::CreateUObject(this, &UHorizonAsync_LeaderboardGetAround::HandleResult)
	);
}

void UHorizonAsync_LeaderboardGetAround::HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow& /*Period*/, const FString& ErrorCode)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Entries);
	}
	else
	{
		OnFailure.Broadcast(FString::Printf(TEXT("Failed to retrieve surrounding scores (%s)."), *ErrorCode));
	}
	SetReadyToDestroy();
}

// ============================================================
// ListBoards
// ============================================================

UHorizonAsync_LeaderboardListBoards* UHorizonAsync_LeaderboardListBoards::ListBoards(const UObject* WorldContextObject)
{
	UHorizonAsync_LeaderboardListBoards* Action = NewObject<UHorizonAsync_LeaderboardListBoards>();
	Action->WorldContext = WorldContextObject;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardListBoards::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->ListBoards(
		FOnLeaderboardBoardsComplete::CreateUObject(this, &UHorizonAsync_LeaderboardListBoards::HandleResult)
	);
}

void UHorizonAsync_LeaderboardListBoards::HandleResult(bool bSuccess, const TArray<FHorizonLeaderboardBoard>& Boards)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Boards);
	}
	else
	{
		OnFailure.Broadcast(TEXT("Failed to list leaderboard boards."));
	}
	SetReadyToDestroy();
}

// ============================================================
// GetReward (TASK-1168)
// ============================================================

UHorizonAsync_LeaderboardGetReward* UHorizonAsync_LeaderboardGetReward::GetReward(const UObject* WorldContextObject, const FString& BoardKey, bool bCommunity)
{
	UHorizonAsync_LeaderboardGetReward* Action = NewObject<UHorizonAsync_LeaderboardGetReward>();
	Action->bCommunityReward = bCommunity;
	Action->WorldContext = WorldContextObject;
	Action->BoardKeyStr = BoardKey;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardGetReward::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("UNKNOWN"), TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->GetReward(BoardKeyStr,
		FOnLeaderboardRewardComplete::CreateUObject(this, &UHorizonAsync_LeaderboardGetReward::HandleResult), bCommunityReward);
}

void UHorizonAsync_LeaderboardGetReward::HandleResult(bool bSuccess, const FHorizonLeaderboardRewardStatus& Reward, const FString& ErrorCode, const FString& ErrorMessage)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Reward);
	}
	else
	{
		OnFailure.Broadcast(ErrorCode, ErrorMessage);
	}
	SetReadyToDestroy();
}

// ============================================================
// ClaimReward (TASK-1168)
// ============================================================

UHorizonAsync_LeaderboardClaimReward* UHorizonAsync_LeaderboardClaimReward::ClaimReward(const UObject* WorldContextObject, const FString& BoardKey, bool bCommunity)
{
	UHorizonAsync_LeaderboardClaimReward* Action = NewObject<UHorizonAsync_LeaderboardClaimReward>();
	Action->bCommunityReward = bCommunity;
	Action->WorldContext = WorldContextObject;
	Action->BoardKeyStr = BoardKey;
	Action->RegisterWithGameInstance(WorldContextObject);
	return Action;
}

void UHorizonAsync_LeaderboardClaimReward::Activate()
{
	UHorizonSubsystem* Subsystem = UHorizonBlueprintLibrary::GetHorizonSubsystem(WorldContext.Get());
	if (!Subsystem || !Subsystem->Leaderboard)
	{
		OnFailure.Broadcast(TEXT("UNKNOWN"), TEXT("horizOn Subsystem or Leaderboard manager not found."));
		SetReadyToDestroy();
		return;
	}

	Subsystem->Leaderboard->ClaimReward(BoardKeyStr,
		FOnLeaderboardRewardClaimComplete::CreateUObject(this, &UHorizonAsync_LeaderboardClaimReward::HandleResult), bCommunityReward);
}

void UHorizonAsync_LeaderboardClaimReward::HandleResult(bool bSuccess, const FHorizonLeaderboardRewardClaim& Claim, const FString& ErrorCode, const FString& ErrorMessage)
{
	if (bSuccess)
	{
		OnSuccess.Broadcast(Claim);
	}
	else
	{
		OnFailure.Broadcast(ErrorCode, ErrorMessage);
	}
	SetReadyToDestroy();
}
