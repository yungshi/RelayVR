#pragma once
#include "CoreMinimal.h"

namespace RelayXR {
enum Key : int { LGrip,RGrip,LTrigger,RTrigger,LStick,RStick,A,B,X,Y,LClick,RClick,Menu,KeyCount };
struct Frame {
    float Channel[KeyCount]{};
    float LY=0,RY=0;
    bool Active=false;
    uint64 Sample=0;
};
Frame Read();
int Projections();
int Frames();
void SetInGame(bool On);
#if WITH_EDITOR
// Test only. Goes through the Meta runtime, not the pawn's input functions.
struct Request {
    Frame Values{};
    bool Pose=false;
    FRotator RightAim=FRotator::ZeroRotator;
    FVector RightPosition=FVector(36,18,-24);
};
void Drive(const Request& R);
#endif
}

