#include "OrbitalCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

void AOrbitalCharacter::SetSuit() {}
void AOrbitalCharacter::Spacewalk(bool Outside) { Notify(TEXT("Airlock offline")); }
void AOrbitalCharacter::Launch(int To) { Notify(TEXT("Flight director offline")); }
void AOrbitalCharacter::UpdateFlight(float Dt) {}
void AOrbitalCharacter::Ascend(float Value) { if(State.Eva) AddMovementInput(FVector::UpVector,Value); }
