#pragma once

#include "Commandlets/Commandlet.h"
#include "FeatherBuildContentCommandlet.generated.h"

UCLASS()
class UFeatherBuildContentCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    UFeatherBuildContentCommandlet();
    virtual int32 Main(const FString& Params) override;
};
