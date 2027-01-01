#include "OrbitalCharacter.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"

void AOrbitalCharacter::Music()
{
    if (!Score && State.Music) {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("RuntimeData/Drift.wav")))) return;
        FWaveModInfo Info;
        if (!Info.ReadWaveInfo(Bytes.GetData(),Bytes.Num()) || *Info.pBitsPerSample!=16) return;
        auto PCM=MakeShared<TArray<uint8>,ESPMode::ThreadSafe>(Info.SampleDataStart,Info.SampleDataSize);
        auto* Track=NewObject<USoundWaveProcedural>(this);
        Track->NumChannels=*Info.pChannels;
        Track->SetSampleRate(*Info.pSamplesPerSec);
        Track->Duration=INDEFINITELY_LOOPING_DURATION;
        Track->bLooping=false;
        Track->OnSoundWaveProceduralUnderflow.BindLambda([PCM](USoundWaveProcedural* Wave,int32){
            Wave->QueueAudio(PCM->GetData(),PCM->Num());
        });
        Track->QueueAudio(PCM->GetData(),PCM->Num());
        Score=UGameplayStatics::CreateSound2D(this,Track,.38f,1,0,nullptr,false,false);
        if (Score) { Score->SetUISound(true); Score->Play(); }
    }
    if (Score) Score->SetPaused(!State.Music);
}
