#include "GLBaseUnitTestCommon.h"
#include <Utils/Camera.h>

namespace ara::GLBaseUnitTest::CameraTest {

using namespace glm;

static vec3 toNdc(const mat4& mvp, const vec3& p) {
    const vec4 c = mvp * vec4(p, 1.f);
    return vec3(c) / c.w;
}

static void expectMatNear(const mat4& a, const mat4& b, float eps = 1e-5f) {
    for (int c = 0; c < 4; c++) {
        for (int r = 0; r < 4; r++) {
            EXPECT_NEAR(a[c][r], b[c][r], eps) << "[" << c << "][" << r << "]\n" << to_string(a) << "\n" << to_string(b);
        }
    }
}

static void expectVecNear(const vec3& a, const vec3& b, float eps = 1e-5f) {
    for (int i = 0; i < 3; i++) {
        EXPECT_NEAR(a[i], b[i], eps) << to_string(a) << " vs " << to_string(b);
    }
}

TEST(CameraTest, DefaultFrustum) {
    Camera cam;
    // frustum -0.5..0.5 at near = 1, camera at z = 1 looking at the origin -> the z = 0 plane is the near plane
    expectVecNear(toNdc(cam.getMVP(), {0, 0, 0}), {0, 0, -1});
    expectVecNear(toNdc(cam.getMVP(), {0.5f, 0.5f, 0}), {1, 1, -1});
    expectVecNear(toNdc(cam.getMVP(), {-0.5f, 0.25f, 0}), {-1, 0.5f, -1});
    expectVecNear(cam.getViewerVec(), {0, 0, 1});
    expectMatNear(cam.getViewMatr(), lookAt(vec3{0, 0, 1}, vec3{0}, vec3{0, 1, 0}));
    EXPECT_EQ(cam.getModelMatr(), mat4(1.f));
}

TEST(CameraTest, PerspectiveFromInitParams) {
    Camera cam(CameraInitParams{.cTyp = camType::perspective, .screenSize = {200, 100}, .cp = {0, 0, 5}, .fov = 90.f});
    EXPECT_FLOAT_EQ(cam.getAspect(), 2.f);
    EXPECT_FLOAT_EQ(cam.getFov(), radians(90.f));
    expectMatNear(cam.getProjectionMatr(), perspective(radians(90.f), 2.f, 1.f, 1000.f));
    // fov 90 -> at distance 5 the visible half height is 5, half width 10
    expectVecNear(vec3(vec2(toNdc(cam.getMVP(), {10, 5, 0})), 0), {1, 1, 0});

    cam.modelTrans(1, 0, 0);
    cam.setScreenSize(100, 100);  // only screen size dependent matrices are rebuilt
    EXPECT_FLOAT_EQ(cam.getAspect(), 1.f);
    EXPECT_EQ(cam.getModelMatr(), translate(vec3{1, 0, 0}));
    expectMatNear(cam.getMVP(), cam.getProjectionMatr() * cam.getViewMatr() * cam.getModelMatr());

    cam.setFixAspectRatio(3.f);
    cam.setScreenSize(100, 100);
    EXPECT_FLOAT_EQ(cam.getAspect(), 3.f);
}

TEST(CameraTest, OrthoFromInitParams) {
    Camera cam(CameraInitParams{.cTyp = camType::ortho, .rect = {-2, 2, -1, 1}, .cp = {0, 0, 10}, .nearLim = 0.f,
                                .farLim = 100.f});
    expectMatNear(cam.getProjectionMatr(), ortho(-2.f, 2.f, -1.f, 1.f, 0.f, 100.f));
    for (const float z : {0.f, 5.f, -50.f}) {  // no perspective division
        expectVecNear(vec3(vec2(toNdc(cam.getMVP(), {2, -1, z})), 0), {1, -1, 0});
    }
    EXPECT_FLOAT_EQ(cam.getLeft(), -2.f);
    EXPECT_FLOAT_EQ(cam.getTop(), 1.f);
}

TEST(CameraTest, MatrixSettersUpdateMvpAndCallback) {
    Camera              cam;
    std::vector<camUpt> calls;
    cam.setUpdtCb([&](camUpt u) { calls.push_back(u); });

    const mat4 model = translate(vec3{1, 2, 3}) * rotate(0.5f, vec3{0, 1, 0}) * glm::scale(vec3{2.f});
    cam.setModelMatr(model);
    cam.setModelMatr(model);  // unchanged -> no update
    expectMatNear(mat4(cam.getNormalMatr()), mat4(mat3(transpose(inverse(model)))));

    const mat4 view = lookAt(vec3{3, 3, 3}, vec3{0}, vec3{0, 1, 0});
    cam.setViewMatr(view);
    const mat4 proj = perspective(1.f, 1.5f, 0.1f, 10.f);
    cam.setProjMatr(proj);
    expectMatNear(cam.getMVP(), proj * view * model);

    cam.modelTrans(1, 0, 0);
    expectMatNear(cam.getModelMatr(), translate(model, vec3{1, 0, 0}));
    cam.modelRot(0.3f, 0, 0, 1);
    expectMatNear(cam.getModelMatr(), rotate(translate(model, vec3{1, 0, 0}), 0.3f, vec3{0, 0, 1}));
    expectMatNear(cam.getMVP(), proj * view * cam.getModelMatr());

    EXPECT_EQ(calls, (std::vector{camUpt::ModelMat, camUpt::ViewMat, camUpt::ProjMat, camUpt::ModelTrans,
                                  camUpt::ModelRot}));
}

TEST(CameraTest, FrustMultOffsetsFrustumEdges) {
    Camera              cam;
    std::vector<camUpt> calls;
    cam.setUpdtCb([&](camUpt u) { calls.push_back(u); });
    const float mult[4]{0.1f, 0.2f, 0.3f, 0.4f};  // bottom, right, top, left offsets
    cam.setFrustMult(mult);
    expectMatNear(cam.getProjectionMatr(), frustum(-0.5f + 0.4f, 0.5f + 0.2f, -0.5f + 0.1f, 0.5f + 0.3f, 1.f, 1000.f));
    EXPECT_EQ(calls, std::vector{camUpt::FrustMult});
}

TEST(CameraTest, SetupPerspective) {
    Camera cam;
    cam.setupPerspective(90.f, 0.f, 0.f, 200, 100);
    // eye centered on the screen, at a distance where the screen exactly fills the vertical fov
    expectVecNear(cam.getCamPos(), {100, 50, 50});
    expectVecNear(cam.getCamLookAt(), {100, 50, 0});
    EXPECT_FLOAT_EQ(cam.getNear(), 5.f);
    EXPECT_FLOAT_EQ(cam.getFar(), 500.f);
    EXPECT_FLOAT_EQ(cam.getAspect(), 2.f);
    EXPECT_NEAR(cam.getTop(), 5.f, 1e-5f);
    EXPECT_NEAR(cam.getBottom(), -5.f, 1e-5f);
    EXPECT_NEAR(cam.getRight(), 10.f, 1e-5f);
    EXPECT_NEAR(cam.getLeft(), -10.f, 1e-5f);

    // the resulting frustum maps the screen rectangle at z = 0 exactly onto the viewport
    cam.buildMatrices();
    expectVecNear(vec3(vec2(toNdc(cam.getMVP(), {200, 100, 0})), 0), {1, 1, 0}, 1e-4f);
    expectVecNear(vec3(vec2(toNdc(cam.getMVP(), {0, 0, 0})), 0), {-1, -1, 0}, 1e-4f);
}

TEST(CameraTest, FishEyeParams) {
    Camera cam;
    EXPECT_FALSE(cam.setFishEyeParam());  // no screen size
    EXPECT_EQ(cam.getFishEyeParam(), (vec4{1, 1, half_pi<float>(), 0}));

    cam.setScreenWidth(100);
    cam.setFisheyeOpenAngle(3.f);
    EXPECT_TRUE(cam.forceUpdtProjMat());
    cam.switchFishEye(true);
    EXPECT_EQ(cam.getFishEyeSwitch(), 1);
    EXPECT_EQ(cam.getFishEyeParam(), (vec4{1, 1, 1.5f, 0}));

    cam.setBorderPix(5);  // camH = 100 / 1 / 2 = 50 -> r = 45 / 50
    EXPECT_NEAR(cam.getFishEyeParam().x, 0.9f, 1e-6f);
    EXPECT_NEAR(cam.getFishEyeParam().y, 0.9f, 1e-6f);

    cam.setFishEyeAspect(2.f);  // camH = 25 -> r = 20 / 25, x is divided by the aspect
    EXPECT_NEAR(cam.getFishEyeParam().x, 0.4f, 1e-6f);
    EXPECT_NEAR(cam.getFishEyeParam().y, 0.8f, 1e-6f);

    cam.setFishEyeAspect(0.5f);  // camW / 2 = 50 -> r = 0.9, y is multiplied by the aspect
    EXPECT_NEAR(cam.getFishEyeParam().x, 0.9f, 1e-6f);
    EXPECT_NEAR(cam.getFishEyeParam().y, 0.45f, 1e-6f);

    cam.setFishEyeAspect(0.5f);
    EXPECT_FALSE(cam.forceUpdtProjMat());  // unchanged value
}

TEST(CameraTest, SimpleSetters) {
    Camera cam;
    cam.setCamPos(1, 2, 3);
    cam.setLookAt(4, 5, 6);
    expectVecNear(cam.getViewerVec(), {-3, -3, -3});
    cam.setClearColor(0.1f, 0.2f, 0.3f, 0.4f);
    EXPECT_EQ(cam.getClearColor(), (vec4{0.1f, 0.2f, 0.3f, 0.4f}));
    cam.setScreenWidth(640);
    cam.setScreenHeight(480);
    EXPECT_EQ(cam.m_screenSize, (vec2{640, 480}));
    EXPECT_EQ(cam.getMVPPtr(), &cam.getMVP()[0][0]);
}

}  // namespace ara::GLBaseUnitTest::CameraTest
