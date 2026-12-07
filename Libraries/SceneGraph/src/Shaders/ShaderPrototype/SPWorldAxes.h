/**
 *	 SPWorldAxes.h
 *
 *  Created by Sven Hahne on 23.09.21
 */

#pragma once

#include "Shaders/ShaderPrototype/ShaderProto.h"

namespace ara {
class SPWorldAxes : public ShaderProtoScenePass {
public:
    SPWorldAxes(sceneData* sd);
    ~SPWorldAxes() = default;

    void rebuildShader(uint nrCameras) override;
    void sendPar(CameraSet* cs, double time, SceneNode* scene, SceneNode* parent, renderPass pass, uint loopNr = 0) override;

private:
    std::vector<glm::mat4> pv_mats;
};
}  // namespace ara
