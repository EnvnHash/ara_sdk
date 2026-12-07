/**
 *	 SPGridFloorAxes.h
 *
 *  Created by Sven Hahne on 23.09.21
 */

#pragma once

#include "Shaders/ShaderPrototype/ShaderProto.h"
#include "Shaders/ShaderUtils/ShaderBuffer.h"

namespace ara {
class SPGridFloorAxes : public ShaderProtoScenePass {
public:
    SPGridFloorAxes(sceneData* sd);
    ~SPGridFloorAxes() = default;

    void rebuildShader(uint nrCameras) override;
    void sendPar(CameraSet* cs, double time, SceneNode* scene, SceneNode* parent, renderPass pass, uint loopNr = 0) override;

};
}  // namespace ara
