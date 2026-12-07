/**
 *	 SPGridFloor.h
 *
 *  Created by Sven Hahne on 23.09.21
 */

#pragma once

#include "Shaders/ShaderPrototype/ShaderProto.h"

namespace ara {
class SPGridFloor : public ShaderProtoScenePass {
public:
    SPGridFloor(sceneData* sd);

    void rebuildShader(uint nrCameras) override;
    void sendPar(CameraSet* cs, double time, SceneNode* scene, SceneNode* parent, renderPass pass, uint loopNr = 0) override;
};
}  // namespace ara
