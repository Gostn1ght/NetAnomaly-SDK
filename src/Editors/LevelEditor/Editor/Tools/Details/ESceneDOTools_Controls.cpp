#include "stdafx.h"
#include "Editor/Utils/SdkGrass.h"

void EDetailManager::CreateControls()
{
    AddControl(SdkGrass::CreateControl(this));
    // frame
    pForm = new UIDOTool();
    ((UIDOTool*)pForm)->DM = this;
    // pFrame = new TfraDetailObject((TComponent*)0, this);
}

void EDetailManager::RemoveControls()
{
    inherited::RemoveControls();
}
