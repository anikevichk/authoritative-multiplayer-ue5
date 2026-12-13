#pragma once

#include "CoreMinimal.h"

/** Estimates the server clock on a client from request/response samples (Cristian's algorithm). */
struct FMClockSync
{
	void AddSample(double ClientSendTime, double ServerTime, double ClientReceiveTime);
	bool HasSamples() const;
	double GetServerTime(double ClientTime) const;
	double GetRoundTripTime() const;

	static constexpr int32 MaxSamples = 10;

private:
	struct FSample{
		double RoundTripTime;
		double Offset;
	};

	TArray<FSample> Samples;
};
