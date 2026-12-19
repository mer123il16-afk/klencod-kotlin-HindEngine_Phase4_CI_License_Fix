#include <fstream>
#include "TestFramework.h"
#include "hind/editor/EditorApi.h"

using namespace hind;

static Json call(EditorApi& api, const std::string& cmd, const std::string& args = "") {
    Json out;
    std::string err;
    std::string raw = api.call(cmd, args);
    if (!Json::parse(raw, out, &err)) { std::printf("    bad json from %s: %s\n", cmd.c_str(), raw.c_str()); return Json(); }
    return out;
}
static bool ok(const Json& j) { return j.at("ok").asBool(); }

TEST(api_requires_project) {
    EngineSession s;
    EditorApi api(s);
    CHECK(!ok(call(api, "create", R"({"name":"A"})")));
    CHECK(!ok(call(api, "hierarchy")));
    CHECK(ok(call(api, "status")));
    CHECK(!call(api, "status").at("hasProject").asBool());
}

TEST(api_rejects_bad_input) {
    TempDir d;
    EngineSession s;
    EditorApi api(s);
    CHECK(ok(call(api, "project.create", R"({"path":")" + (d.path / "p").string() + R"(","name":"G"})")));
    CHECK(!ok(call(api, "nonsense")));
    CHECK(!ok(call(api, "create", "{not json")));
    CHECK(!ok(call(api, "select", R"({"id":"zz"})")));
    CHECK(!ok(call(api, "select", R"({"id":"00000000000000000000000000000001"})")));
    CHECK(!ok(call(api, "setTool", R"({"tool":"laser"})")));
    CHECK(!ok(call(api, "setTransform", R"({"id":"abc","position":[1,2,3]})")));
    CHECK(!ok(call(api, "undo")));  // لا شيء للتراجع
    CHECK(!ok(call(api, "layout.setSceneFraction", R"({"value":5})")));
    CHECK(!ok(call(api, "layout.setLanguage", R"({"language":"zz"})")));
    CHECK(!call(api, "create", R"({"name":""})").at("error").asString().empty());
}

TEST(api_full_editing_flow_with_persistence) {
    TempDir d;
    std::string path = (d.path / "p").string();
    std::string camId;
    {
        EngineSession s;
        EditorApi api(s);
        CHECK(ok(call(api, "project.create", R"({"path":")" + path + R"(","name":"Game"})")));
        Json h = call(api, "hierarchy");
        CHECK_EQ(h.at("nodes").size(), 2u);
        CHECK_EQ(h.at("nodes")[0].at("name").asString(), std::string("Main Camera"));
        camId = h.at("nodes")[0].at("id").asString();

        Json c = call(api, "create", R"({"name":"Player"})");
        CHECK(ok(c));
        std::string pid = c.at("id").asString();
        CHECK(call(api, "status").at("dirty").asBool());
        CHECK(ok(call(api, "setTransform", R"({"id":")" + pid + R"(","position":[1,2,3],"rotationEuler":[0,90,0],"scale":[2,2,2]})")));
        Json insp = call(api, "inspector", R"({"id":")" + pid + R"("})");
        CHECK_NEAR(insp.at("transform").at("position")[1].asNumber(), 2, 1e-6);
        CHECK_NEAR(insp.at("transform").at("rotationEuler")[1].asNumber(), 90, 1e-3);
        CHECK(ok(call(api, "addComponent", R"({"id":")" + pid + R"(","type":"Rigidbody"})")));
        CHECK(ok(call(api, "setComponent", R"({"id":")" + pid + R"(","index":0,"data":{"mass":70}})")));
        CHECK(!ok(call(api, "setComponent", R"({"id":")" + pid + R"(","index":0,"data":{"mass":"heavy"}})")));
        CHECK(ok(call(api, "reparent", R"({"id":")" + pid + R"(","parent":")" + camId + R"("})")));
        CHECK_EQ(call(api, "hierarchy").at("nodes")[1].at("depth").asInt(), 1);
        CHECK(ok(call(api, "undo")));  // تراجع عن reparent
        CHECK_EQ(call(api, "hierarchy").at("nodes")[1].at("depth").asInt(), 0);
        CHECK(call(api, "status").at("canRedo").asBool());
        CHECK(ok(call(api, "redo")));
        CHECK(ok(call(api, "project.save")));
        CHECK(!call(api, "status").at("dirty").asBool());
        CHECK(ok(call(api, "layout.setSceneFraction", R"({"value":0.4})")));
        CHECK(ok(call(api, "layout.setLanguage", R"({"language":"en"})")));
        CHECK(ok(call(api, "layout.moveTab", R"({"id":"console","order":0})")));
        CHECK(ok(call(api, "project.close")));
    }
    EngineSession s2;
    EditorApi api2(s2);
    CHECK(ok(call(api2, "project.open", R"({"path":")" + path + R"("})")));
    Json h = call(api2, "hierarchy");
    CHECK_EQ(h.at("nodes").size(), 3u);
    CHECK_EQ(h.at("nodes")[1].at("name").asString(), std::string("Player"));
    CHECK_EQ(h.at("nodes")[1].at("depth").asInt(), 1);  // ابن الكاميرا كما حُفظ
    std::string pid = h.at("nodes")[1].at("id").asString();
    Json insp = call(api2, "inspector", R"({"id":")" + pid + R"("})");
    CHECK_NEAR(insp.at("components")[0].at("data").at("mass").asNumber(), 70, 1e-6);
    Json lay = call(api2, "layout.get").at("layout");
    CHECK_NEAR(lay.at("sceneFraction").asNumber(), 0.4, 1e-6);
    CHECK_EQ(lay.at("language").asString(), std::string("en"));
    CHECK_EQ(lay.at("panels")[0].at("id").asString(), std::string("console"));
    CHECK(!call(api2, "status").at("dirty").asBool());
    CHECK(!call(api2, "status").at("canUndo").asBool());  // تاريخ جديد لكل جلسة
}

TEST(api_touch_editing_via_scene_view) {
    TempDir d;
    EngineSession s;
    EditorApi api(s);
    CHECK(ok(call(api, "project.create", R"({"path":")" + (d.path / "p").string() + R"(","name":"G"})")));
    Json c = call(api, "create", R"({"name":"Box"})");
    std::string id = c.at("id").asString();
    Editor& ed = s.editor();
    ed.camera.yawDeg = 0; ed.camera.pitchDeg = 0; ed.camera.target = {0, 0, 0}; ed.camera.distance = 20;
    // نقرة على المركز تلتقط الصندوق (الكاميرا الافتراضية في المشهد عند z=-10 لكنها خلفنا)
    ed.clearSelection();
    float sx, sy;
    ed.camera.project({0, 0, 0}, 800, 600, sx, sy);
    Json p = call(api, "pick", "{\"x\":" + std::to_string(sx) + ",\"y\":" + std::to_string(sy) + ",\"w\":800,\"h\":600}");
    CHECK(ok(p));
    CHECK(!p.at("id").asString().empty());
    // اللقطة اختارت شيئاً (الصندوق أو الكاميرا الافتراضية)؛ نختار الصندوق صراحة ثم نسحب
    CHECK(ok(call(api, "select", R"({"id":")" + id + R"("})")));
    GizmoFrame f = ed.gizmoFrame(s.scene().findById(Guid{}) ? nullptr : ed.primary());
    float x0, y0, x1, y1;
    ed.camera.project(f.origin + Vec3(f.size * 0.5f, 0, 0), 800, 600, x0, y0);
    ed.camera.project(f.origin + Vec3(f.size * 0.5f + 3, 0, 0), 800, 600, x1, y1);
    CHECK(ok(call(api, "gizmo.begin", "{\"x\":" + std::to_string(x0) + ",\"y\":" + std::to_string(y0) + ",\"w\":800,\"h\":600}")));
    CHECK(ok(call(api, "gizmo.drag", "{\"x\":" + std::to_string(x1) + ",\"y\":" + std::to_string(y1) + ",\"w\":800,\"h\":600}")));
    CHECK(ok(call(api, "gizmo.end")));
    Json insp = call(api, "inspector", R"({"id":")" + id + R"("})");
    CHECK_NEAR(insp.at("transform").at("position")[0].asNumber(), 3, 0.05);
    CHECK_EQ(call(api, "status").at("undoLabel").asString(), std::string("تحويل"));
    CHECK(!ok(call(api, "gizmo.begin", R"({"x":1,"y":1,"w":800,"h":600})")));
    CHECK(call(api, "camera.orbit", R"({"dx":10,"dy":5})").at("ok").asBool());
    CHECK(!api.renderLines(800, 600).empty());
}

TEST(api_assets_and_console) {
    TempDir d;
    EngineSession s;
    EditorApi api(s);
    CHECK(ok(call(api, "project.create", R"({"path":")" + (d.path / "p").string() + R"(","name":"G"})")));
    std::ofstream(d.path / "p/Assets/Textures/t.png") << "x";
    Json r = call(api, "project.scan");
    CHECK(ok(r));
    CHECK_EQ(r.at("summary").asString().find("جديد: 1") != std::string::npos, true);
    Json l = call(api, "assets.list", R"({"type":"Texture"})");
    CHECK_EQ(l.at("assets").size(), 1u);
    CHECK_EQ(l.at("assets")[0].at("path").asString(), std::string("Assets/Textures/t.png"));
    CHECK(call(api, "console").at("entries").size() > 0);
    CHECK(ok(call(api, "console.clear")));
    CHECK_EQ(call(api, "console").at("entries").size(), 0u);
}

TEST(session_recovered_scene_is_dirty) {
    TempDir d;
    std::string path = (d.path / "p").string();
    {
        EngineSession s;
        CHECK(s.createProject(path, "G").ok);
        CHECK(s.editor().createObject("Unsaved").ok);
        s.closeProject();
        std::ofstream(d.path / "p/Library/session.lock") << "999999999";
    }
    EngineSession s2;
    CHECK(s2.openProject(path).ok);
    CHECK(s2.dirty());  // المستعاد لم يُحفظ بعد
    CHECK(s2.save().ok);
    CHECK(!s2.dirty());
}
