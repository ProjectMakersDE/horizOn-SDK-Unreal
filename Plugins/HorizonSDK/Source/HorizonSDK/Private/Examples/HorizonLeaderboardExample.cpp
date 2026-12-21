// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Examples/HorizonLeaderboardExample.h"
#include "HorizonSubsystem.h"
#include "Managers/HorizonAuthManager.h"
#include "Managers/HorizonLeaderboardManager.h"
#include "Engine/GameInstance.h"

AHorizonLeaderboardExample::AHorizonLeaderboardExample()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AHorizonLeaderboardExample::BeginPlay()
{
	Super::BeginPlay();

	UGameInstance* GameInstance = GetGameInstance();
	UHorizonSubsystem* Horizon = GameInstance ? GameInstance->GetSubsystem<UHorizonSubsystem>() : nullptr;
	if (!Horizon)
	{
		UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] horizOn subsystem not available."));
		return;
	}

	Horizon->OnConnected.AddUniqueDynamic(this, &AHorizonLeaderboardExample::HandleConnected);
	Horizon->OnConnectionFailed.AddUniqueDynamic(this, &AHorizonLeaderboardExample::HandleConnectionFailed);

	UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] Connecting..."));
	Horizon->ConnectToServer();
}

void AHorizonLeaderboardExample::HandleConnectionFailed(const FString& ErrorMessage)
{
	UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] Connection failed: %s"), *ErrorMessage);
}

void AHorizonLeaderboardExample::HandleConnected()
{
	UGameInstance* GameInstance = GetGameInstance();
	UHorizonSubsystem* Horizon = GameInstance ? GameInstance->GetSubsystem<UHorizonSubsystem>() : nullptr;
	if (!Horizon || !Horizon->Auth || !Horizon->Leaderboard)
	{
		UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] Auth or Leaderboard manager not available."));
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] Connected. Signing in..."));

	UHorizonLeaderboardManager* Leaderboard = Horizon->Leaderboard;
	const FString BoardKey = PeriodBoardKey.TrimStartAndEnd();
	const bool bCommunity = bCommunityReward;

	// Score submission requires a signed-in user, so sign up anonymously first.
	Horizon->Auth->SignUpAnonymous(TEXT("ExamplePlayer"), FOnAuthComplete::CreateLambda(
		[Leaderboard, BoardKey, bCommunity](bool bAuthSuccess)
		{
			if (!bAuthSuccess)
			{
				UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] FAILED: sign-up did not complete."));
				return;
			}

			Leaderboard->SubmitScore(42000, FOnRequestComplete::CreateLambda(
				[Leaderboard, BoardKey, bCommunity](bool bSubmitSuccess, const FString& ErrorMessage)
				{
					if (!bSubmitSuccess)
					{
						UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] FAILED to submit score: %s"), *ErrorMessage);
						return;
					}

					UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] Score submitted. Fetching top 5..."));

					Leaderboard->GetTop(5, false, FOnLeaderboardEntriesComplete::CreateLambda(
						[Leaderboard, BoardKey, bCommunity](bool bTopSuccess, const TArray<FHorizonLeaderboardEntry>& Entries)
						{
							if (!bTopSuccess)
							{
								UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] FAILED to fetch leaderboard."));
								return;
							}

							UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] SUCCESS: %d entries"), Entries.Num());
							for (const FHorizonLeaderboardEntry& Entry : Entries)
							{
								UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample]   #%d %s %lld"),
									Entry.Position, *Entry.Username, Entry.Score);
							}

							if (!BoardKey.IsEmpty())
							{
								RunPeriodFlow(Leaderboard, BoardKey, bCommunity);
							}
						}));
				}));
		}));
}

void AHorizonLeaderboardExample::RunPeriodFlow(UHorizonLeaderboardManager* Leaderboard, const FString& BoardKey, bool bCommunity)
{
	// Previous period: 404 NO_PREVIOUS_PERIOD until the board's first period has ended.
	Leaderboard->GetTopForPeriod(BoardKey, EHorizonLeaderboardPeriod::Previous, 3, false, FOnLeaderboardPeriodEntriesComplete::CreateLambda(
		[Leaderboard, BoardKey, bCommunity](bool bSuccess, const TArray<FHorizonLeaderboardEntry>& Entries, const FHorizonLeaderboardPeriodWindow& Period, const FString& ErrorCode)
		{
			if (bSuccess)
			{
				UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] Previous period %s .. %s: %d entries"),
					*Period.Start, *Period.End, Entries.Num());
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] No previous period (%s)."), *ErrorCode);
			}

			Leaderboard->GetReward(BoardKey, FOnLeaderboardRewardComplete::CreateLambda(
				[Leaderboard, BoardKey, bCommunity](bool bRewardSuccess, const FHorizonLeaderboardRewardStatus& Reward, const FString& RewardCode, const FString&)
				{
					if (!bRewardSuccess)
					{
						UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] FAILED to read the reward: %s"), *RewardCode);
						return;
					}
					UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] %s reward %s"), bCommunity ? TEXT("Community") : TEXT("Rank"), *Reward.StatusName);
					if (Reward.Status != EHorizonLeaderboardRewardState::Available)
					{
						return;
					}

					// Only the user id is sent: the server decides rank and amounts.
					Leaderboard->ClaimReward(BoardKey, FOnLeaderboardRewardClaimComplete::CreateLambda(
						[](bool bClaimSuccess, const FHorizonLeaderboardRewardClaim& Claim, const FString& ClaimCode, const FString&)
						{
							if (!bClaimSuccess)
							{
								// REWARD_CONFLICT and RATE_LIMITED may be sent again (IsRewardClaimRetryable).
								UE_LOG(LogTemp, Error, TEXT("[LeaderboardExample] FAILED to claim: %s (retryable: %s)"), *ClaimCode,
									UHorizonLeaderboardManager::IsRewardClaimRetryable(ClaimCode) ? TEXT("yes") : TEXT("no"));
								return;
							}
							for (const FHorizonLeaderboardRewardValue& Value : Claim.Reward.Values)
							{
								UE_LOG(LogTemp, Log, TEXT("[LeaderboardExample] %s %s +%lld"),
									Claim.bAlreadyClaimed ? TEXT("Already claimed") : TEXT("Claimed"), *Value.Key, Value.Amount);
							}
						}), bCommunity);
				}), bCommunity);
		}));
}
