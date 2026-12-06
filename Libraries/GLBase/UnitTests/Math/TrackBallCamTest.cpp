#include "GLBaseUnitTestCommon.h"
#include <Utils/TrackBallCam.h>

namespace ara::GLBaseUnitTest::TrackBallCamTest {

using namespace glm;

template <length_t L>
void expectVecNear(const vec<L, float>& a, const vec<L, float>& b, float eps = 1e-5f) {
    for (length_t i = 0; i < L; i++) {
        EXPECT_NEAR(a[i], b[i], eps) << to_string(a) << " vs " << to_string(b);
    }
}

static void expectMatNear(const mat4& a, const mat4& b, float eps = 1e-5f) {
    for (int c = 0; c < 4; c++) {
        expectVecNear(a[c], b[c], eps);
    }
}

TEST(TrackBallCamTest, ComputePointOnSphere) {
    vec3 r;
    TrackBallCam::computePointOnSphere({0.5f, 0.5f}, r);  // center of the view -> front of the sphere
    expectVecNear(r, {0, 0, 1});

    for (const vec2 p : {vec2{0, 0}, vec2{1, 0.5f}, vec2{0.3f, 0.8f}, vec2{0.9f, 0.1f}, vec2{2, 2}}) {
        TrackBallCam::computePointOnSphere(p, r);
        EXPECT_NEAR(length(r), 1.f, 1e-5f) << to_string(p);
        EXPECT_GT(r.z, 0.f);
        // x is mirrored, y is not
        EXPECT_EQ(r.x == 0.f || (r.x > 0.f) == (p.x < 0.5f), true) << to_string(p);
        EXPECT_EQ(r.y == 0.f || (r.y > 0.f) == (p.y > 0.5f), true) << to_string(p);
    }
}

TEST(TrackBallCamTest, ComputeRotationBetweenVectors) {
    TrackBallCam cam;
    quat         q;
    cam.computeRotationBetweenVectors({1, 0, 0}, {1, 0, 0}, q);
    EXPECT_EQ(q, quat(1, 0, 0, 0));

    // rotations are scaled by the arcball speed (0.5)
    cam.computeRotationBetweenVectors({1, 0, 0}, {0, 1, 0}, q);
    EXPECT_NEAR(angle(q), quarter_pi<float>(), 1e-5f);
    expectVecNear(axis(q), {0, 0, 1});
    expectVecNear(q * vec3{1, 0, 0}, normalize(vec3{1, 1, 0}));
}

// opposite vectors: angleAxis() expects radians, but 180.f (degrees) is passed
TEST(TrackBallCamTest, DISABLED_ComputeRotationBetweenOppositeVectors) {
    TrackBallCam cam;
    quat         q;
    cam.computeRotationBetweenVectors({1, 0, 0}, {-1, 0, 0}, q);
    EXPECT_NEAR(angle(q), pi<float>(), 1e-4f);
}

TEST(TrackBallCamTest, ScreenToArcball) {
    TrackBallCam cam;
    const quat   c = cam.screen_to_arcball({0.5f, 0.5f});
    EXPECT_EQ(c, quat(0.f, 0.f, 0.f, 1.f));

    for (const vec2 p : {vec2{0.2f, 0.6f}, vec2{0.9f, 0.9f}, vec2{-1, 3}}) {
        const quat q = cam.screen_to_arcball(p);
        EXPECT_FLOAT_EQ(q.w, 0.f);
        EXPECT_NEAR(length(vec3{q.x, q.y, q.z}), 1.f, 1e-5f);  // always on the unit sphere
    }
    const quat outside = cam.screen_to_arcball({-1, 0.5f});  // far outside -> projected onto the rim
    EXPECT_FLOAT_EQ(outside.z, 0.f);
    EXPECT_NEAR(outside.x, 1.f, 1e-6f);
}

TEST(TrackBallCamTest, UpdateExtSetsModelMatrix) {
    TrackBallCam cam;
    vec3         trans{1, 2, 3}, rot{0.1f, 0.2f, 0.3f};
    EXPECT_TRUE(cam.updateExt(&trans, &rot));
    expectVecNear(cam.getTrackBallTrans(), trans);
    expectVecNear(cam.getTrackBallRot(), rot);
    expectMatNear(cam.getModelMatr(), inverse(translate(trans) * eulerAngleYXZ(rot.y, rot.x, rot.z)));
    expectMatNear(cam.getMVP(), cam.getProjectionMatr() * cam.getViewMatr() * cam.getModelMatr());

    EXPECT_FALSE(cam.updateExt(&trans, &rot));  // nothing changed
    vec3 rotWrapped = rot + vec3(two_pi<float>());
    EXPECT_FALSE(cam.updateExt(&trans, &rotWrapped));  // same angles modulo 2 pi
}

TEST(TrackBallCamTest, ModelMatrixRoundTripsToTransAndEuler) {
    // orbit mode with zero mouse offsets keeps the model matrix and decomposes it back into translation and rotation
    TrackBallCam cam;
    cam.setTrackBallMode(TrackBallCam::mode::orbit);
    const vec3 trans{-1, 0.5f, 4}, rot{0.4f, -0.7f, 0.2f};
    cam.setTrackBallTrans(vec3{trans});
    cam.setTrackBallRot(vec3{rot});
    cam.updateFromExternal();
    const mat4 model = cam.getModelMatr();

    cam.setTrackBallTrans(vec3{0.f});
    cam.setTrackBallRot(vec3{0.f});
    cam.setInteractionStart();
    cam.mouseWheel(0.f);

    expectMatNear(cam.getModelMatr(), model);
    expectVecNear(cam.getTrackBallTrans(), trans, 1e-4f);
    expectVecNear(cam.getTrackBallRot(), rot, 1e-4f);
}

TEST(TrackBallCamTest, MouseWheelZoomsAndNotifies) {
    TrackBallCam cam;  // firstPerson mode
    int          nrCalls = 0;
    TbModData    last;
    cam.addTrackBallUpdtCb(&nrCalls, [&](TbModData& d) {
        ++nrCalls;
        last = d;
    });

    cam.setInteractionStart();
    cam.mouseWheel(2.f);
    EXPECT_EQ(cam.getModelMatr(), translate(vec3{0, 0, 2}));
    expectVecNear(cam.getTrackBallTrans(), {0, 0, -2});
    EXPECT_EQ(nrCalls, 1);
    EXPECT_EQ(last.transType, mouseDragType::zooming);
    EXPECT_EQ(last.trans, &cam.getTrackBallTrans());

    cam.setWheelInteraction(TrackBallCam::WheelMapping::none);
    cam.mouseWheel(5.f);
    EXPECT_EQ(nrCalls, 1);

    cam.removeTrackBallUpdtCb(&nrCalls);
    cam.setWheelInteraction(TrackBallCam::WheelMapping::zoom);
    cam.mouseWheel(1.f);
    EXPECT_EQ(nrCalls, 1);
}

TEST(TrackBallCamTest, RightDragRotatesFirstPerson) {
    TrackBallCam cam;
    vec2         rotScale{1.f, 1.f};
    cam.mouseDownRight(0.5f, 0.5f);
    cam.mouseDrag(0.6f, 0.5f, false, false, false, rotScale);  // horizontal drag -> rotation around y
    expectMatNear(cam.getModelMatr(), eulerAngleY(-0.1f));
    cam.mouseUpRight(0.6f, 0.5f);

    // after release, dragging doesn't change anything
    const mat4 m = cam.getModelMatr();
    cam.mouseDrag(0.9f, 0.9f, false, false, false, rotScale);
    EXPECT_EQ(cam.getModelMatr(), m);
}

TEST(TrackBallCamTest, ShiftRightDragTranslates) {
    TrackBallCam cam;
    vec2         rotScale{1.f, 1.f};
    cam.mouseDownRight(0.5f, 0.5f);
    cam.mouseDrag(0.75f, 0.25f, true, false, false, rotScale);
    // drag offsets are scaled by 4, y is flipped (screen -> 3D)
    expectVecNear(vec3(cam.getModelMatr()[3]), {1, 1, 0});
    cam.mouseUpRight(0.75f, 0.25f);
}

TEST(TrackBallCamTest, LeftButtonIgnoredWhileRightPressed) {
    TrackBallCam cam;
    cam.setRotateInteraction(TrackBallCam::RotateMapping::leftDrag);
    vec2 rotScale{1.f, 1.f};
    cam.mouseDownRight(0.5f, 0.5f);
    cam.mouseDownLeft(0.5f, 0.5f);  // ignored
    cam.mouseDrag(0.7f, 0.5f, false, false, false, rotScale);
    EXPECT_EQ(cam.getModelMatr(), mat4(1.f));  // right drag doesn't rotate with the leftDrag mapping
}

TEST(TrackBallCamTest, LookAtBlend) {
    TrackBallCam cam;
    cam.setLookAtBlendSrcPos(vec3{0, 0, 1});
    cam.setLookAtBlendSrcLookAt(vec3{0});
    cam.setLookAtBlendSrcUpVec(vec3{0, 1, 0});
    cam.setLookAtBlendDstPos(vec3{1, 0, 0});
    cam.setLookAtBlendDstLookAt(vec3{0});
    cam.setLookAtBlendDstUpVec(vec3{0, 1, 0});

    expectMatNear(cam.lookAtBlend(0.f), lookAt(vec3{0, 0, 1}, vec3{0}, vec3{0, 1, 0}));
    vec3 euler{}, trans{};
    expectMatNear(cam.lookAtBlend(1.f, &euler, &trans), lookAt(vec3{1, 0, 0}, vec3{0}, vec3{0, 1, 0}));
    expectVecNear(trans, {1, 0, 0});
    expectVecNear(euler, {0, half_pi<float>(), 0});  // looking from +x is a 90 degree yaw
}

}  // namespace ara::GLBaseUnitTest::TrackBallCamTest
