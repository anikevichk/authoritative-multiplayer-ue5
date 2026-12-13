#include "Player/MClockSync.h"

void FMClockSync::AddSample(double ClientSendTime, double ServerTime, double ClientReceiveTime){
	/** Stores one measurement (round trip time and clock offset), keeping only the newest samples. */
	const double RoundTripTime = ClientReceiveTime - ClientSendTime;
	if (RoundTripTime < 0.0) return;

	Samples.Add({RoundTripTime, ServerTime + RoundTripTime * 0.5 - ClientReceiveTime});
	if (Samples.Num() > MaxSamples) Samples.RemoveAt(0);
}

bool FMClockSync::HasSamples() const{
	/** Returns true once at least one measurement has arrived. */
	return !Samples.IsEmpty();
}

double FMClockSync::GetServerTime(double ClientTime) const{
	/** Returns the estimated server time, using the sample with the shortest round trip. */
	if (Samples.IsEmpty()) return ClientTime;

	const FSample* Best = &Samples[0];
	for (const FSample& Sample : Samples){
		if (Sample.RoundTripTime < Best->RoundTripTime) Best = &Sample;
	}
	return ClientTime + Best->Offset;
}

double FMClockSync::GetRoundTripTime() const{
	/** Returns the average round trip time of the stored samples, which follows the current network delay. */
	if (Samples.IsEmpty()) return 0.0;

	double Sum = 0.0;
	for (const FSample& Sample : Samples) Sum += Sample.RoundTripTime;
	return Sum / Samples.Num();
}
