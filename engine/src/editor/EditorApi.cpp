#include "hind/editor/EditorApi.h"

#include <algorithm>
#include <functional>

#include "hind/Log.h"
#include "hind/Version.h"
#include "hind/editor/SceneViewRender.h"

namespace hind {
namespace {

Json okJson() { Json j = Json::object(); j.set("ok", Json(true)); return j; }
Json errJson(const std::string& e) { Json j = Json::object(); j.set("ok", Json(false)); j.set("error", Json(e)); return j; }
Json fromResult(const Result& r) { return r ? okJson() : errJson(r.error); }

bool getGuid(const Json& a, const char* key, Guid& out) { return Guid::parse(a.at(key).asString(), out) && !out.isNull(); }

bool numArray3(const Json& j, Vec3& out) { return vec3FromJson(j, out); }

Json hierarchyJson(EngineSession& s) {
    Json arr = Json::array();
    Editor& ed = s.editor();
    std::function<void(const GameObject*, int)> walk = [&](const GameObject* g, int depth) {
        Json o = Json::object();
        o.set("id", Json(g->id().toString()));
        o.set("name", Json(g->name()));
        o.set("depth", Json(depth));
        o.set("active", Json(g->active()));
        o.set("selected", Json(ed.isSelected(g->id())));
        o.set("children", Json(static_cast<int>(g->children().size())));
        arr.push(std::move(o));
        for (auto* c : g->children()) walk(c, depth + 1);
    };
    for (auto* r : s.scene().roots()) walk(r, 0);
    Json j = okJson();
    j.set("nodes", std::move(arr));
    return j;
}

Json statusJson(EngineSession& s) {
    Editor& ed = s.editor();
    Json j = okJson();
    j.set("engine", Json(std::string(HIND_ENGINE_NAME) + " " + HIND_ENGINE_VERSION));
    j.set("hasProject", Json(s.hasProject()));
    j.set("project", Json(s.hasProject() ? s.project()->info().name : std::string()));
    j.set("dirty", Json(s.dirty()));
    j.set("canUndo", Json(ed.history.canUndo()));
    j.set("canRedo", Json(ed.history.canRedo()));
    j.set("undoLabel", Json(ed.history.undoLabel()));
    j.set("redoLabel", Json(ed.history.redoLabel()));
    j.set("tool", Json(toolName(ed.tool)));
    j.set("snap", Json(ed.snapEnabled));
    j.set("selectionCount", Json(static_cast<int>(ed.selection().size())));
    j.set("objectCount", Json(static_cast<int>(s.scene().objectCount())));
    j.set("crashedLastSession", Json(s.hasProject() && s.project()->crashedLastSession()));
    j.set("recovered", Json(s.hasProject() && s.dirty() && !ed.history.isDirty()));
    return j;
}

Json inspectorJson(EngineSession& s, const Guid& id) {
    GameObject* g = s.scene().findById(id);
    if (!g) return errJson("الكائن غير موجود");
    Json j = okJson();
    j.set("id", Json(id.toString()));
    j.set("name", Json(g->name()));
    j.set("active", Json(g->active()));
    Json t = Json::object();
    t.set("position", vec3ToJson(g->transform.position));
    t.set("rotationEuler", vec3ToJson(g->transform.rotation.toEulerDeg()));
    t.set("scale", vec3ToJson(g->transform.scale));
    j.set("transform", std::move(t));
    Json comps = Json::array();
    int i = 0;
    for (auto& c : g->components()) {
        Json o = Json::object();
        o.set("index", Json(i++));
        o.set("type", Json(c->typeName()));
        o.set("data", c->serialize());
        comps.push(std::move(o));
    }
    j.set("components", std::move(comps));
    Json addable = Json::array();
    for (auto& n : ComponentRegistry::instance().names()) addable.push(Json(n));
    j.set("addable", std::move(addable));
    return j;
}

}  // namespace

std::string EditorApi::call(const std::string& cmd, const std::string& argsJson) {
    Json args = Json::object();
    if (!argsJson.empty()) {
        std::string err;
        if (!Json::parse(argsJson, args, &err) || !args.isObject()) return errJson("معاملات غير صالحة: " + err).dump();
    }
    return call(cmd, args).dump();
}

ImportManager* EditorApi::importManager() {
    Project* p = s_.project();
    if (!p) { im_.reset(); imProject_ = nullptr; return nullptr; }
    if (p != imProject_) { im_ = std::make_unique<ImportManager>(*p); imProject_ = p; }
    return im_.get();
}

std::vector<float> EditorApi::renderLines(float w, float h) { return flattenLines(buildSceneViewLines(s_.editor(), w, h)); }

Json EditorApi::call(const std::string& cmd, const Json& a) {
    Editor& ed = s_.editor();
    auto needProject = [&]() { return s_.hasProject(); };
    if (cmd.rfind("project.", 0) != 0 && cmd != "status" && cmd != "console" && !needProject())
        return errJson("لا يوجد مشروع مفتوح");

    // ---------------- المشروع
    if (cmd == "status") return statusJson(s_);
    if (cmd == "project.create" || cmd == "project.open" || cmd == "project.close") { im_.reset(); imProject_ = nullptr; }
    if (cmd == "project.create") return fromResult(s_.createProject(a.at("path").asString(), a.at("name").asString()));
    if (cmd == "project.open") return fromResult(s_.openProject(a.at("path").asString()));
    if (cmd == "project.close") { s_.closeProject(); return okJson(); }
    if (cmd == "project.save") return fromResult(s_.save());
    if (cmd == "project.scan") {
        std::string sum;
        Result r = s_.scanAssets(sum);
        Json j = fromResult(r);
        if (r) j.set("summary", Json(sum));
        return j;
    }

    // ---------------- الأصول
    if (cmd == "assets.list") {
        AssetType t = assetTypeFromName(a.at("type").asString("Unknown"));
        Json arr = Json::array();
        for (auto& r : s_.project()->assets().query(t, a.at("filter").asString())) {
            Json o = Json::object();
            o.set("guid", Json(r.guid.toString())); o.set("path", Json(r.path));
            o.set("type", Json(assetTypeName(r.type))); o.set("size", Json(r.size));
            arr.push(std::move(o));
        }
        Json j = okJson();
        j.set("assets", std::move(arr));
        return j;
    }

    // ---------------- الاستيراد
    if (cmd.rfind("import.", 0) == 0 || cmd == "assets.reimport" || cmd == "assets.preview" || cmd == "assets.missingRefs") {
        Project* proj = s_.project();
        ImportManager* im = importManager();
        if (!proj || !im) return errJson("لا يوجد مشروع مفتوح");
        if (cmd == "import.analyze") {
            std::string path = a.at("path").asString();
            if (path.empty()) return errJson("المسار مطلوب");
            Analysis an;
            Result r = im->analyze(path, an);
            if (!r) return errJson(r.error);
            Json j = okJson(); j.set("analysis", an.toJson()); return j;
        }
        if (cmd == "import.run") {
            std::string id = a.at("id").asString();
            if (id.empty()) return errJson("معرّف الاستيراد مطلوب");
            std::vector<std::string> sel;
            for (auto& x : a.at("selected").items()) sel.push_back(x.asString());
            ImportReport rep;
            Result r = im->run(id, sel, rep);
            if (!r) return errJson(r.error);
            Json j = okJson(); j.set("report", rep.toJson()); return j;
        }
        if (cmd == "import.cancel") {
            std::string id = a.at("id").asString();
            if (id.empty()) return errJson("معرّف الاستيراد مطلوب");
            return fromResult(im->cancel(id));
        }
        auto findRec = [&](const Json& args, AssetRecord& out) -> bool {
            Guid g;
            if (Guid::parse(args.at("guid").asString(), g)) { if (auto* r = proj->assets().findByGuid(g)) { out = *r; return true; } }
            if (auto* r = proj->assets().findByPath(args.at("path").asString())) { out = *r; return true; }
            return false;
        };
        auto statusJson = [](const AssetImportResult& r) {
            Json o = Json::object(); o.set("status", Json(importStatusName(r.status))); o.set("note", Json(r.note));
            o.set("skipped", Json(r.skipped)); o.set("info", r.info);
            Json w = Json::array(); for (auto& x : r.warnings) w.push(Json(x));
            o.set("warnings", std::move(w)); return o;
        };
        if (cmd == "assets.reimport") {
            if (a.at("all").asBool(false)) {
                int re = 0, sk = 0, failed = 0;
                for (auto& rec : proj->assets().all()) {
                    if (rec.type != AssetType::Model && rec.type != AssetType::Texture && rec.type != AssetType::Audio) continue;
                    AssetImportResult r = importAsset(*proj, rec, false);
                    if (r.skipped) ++sk; else ++re;
                    if (r.status == ImportStatus::Failed) ++failed;
                }
                Json j = okJson(); j.set("reimported", Json(re)); j.set("skipped", Json(sk)); j.set("failed", Json(failed)); return j;
            }
            AssetRecord rec;
            if (!findRec(a, rec)) return errJson("الأصل غير موجود");
            Json j = okJson(); j.set("result", statusJson(importAsset(*proj, rec, a.at("force").asBool(false)))); return j;
        }
        if (cmd == "assets.preview") {
            AssetRecord rec;
            if (!findRec(a, rec)) return errJson("الأصل غير موجود");
            std::string txt; Json info;
            if (!fs::readFile(proj->root() / "Library/ImportInfo" / (rec.guid.toString() + ".json"), txt, nullptr, 4 << 20) || !Json::parse(txt, info))
                return errJson("لم يُستورد هذا الأصل بعد");
            Json j = okJson(); j.set("path", Json(rec.path)); j.set("type", Json(assetTypeName(rec.type)));
            j.set("status", info.at("status")); j.set("note", info.at("note")); j.set("info", info.at("info")); j.set("warnings", info.at("warnings"));
            return j;
        }
        if (cmd == "assets.missingRefs") {  // ملفات مرتبطة بنماذج (mtl/bin/خامات) لم تعد موجودة
            Json arr = Json::array();
            for (auto& rec : proj->assets().query(AssetType::Model)) {
                std::string txt; Json info;
                if (!fs::readFile(proj->root() / "Library/ImportInfo" / (rec.guid.toString() + ".json"), txt, nullptr, 4 << 20) || !Json::parse(txt, info)) continue;
                for (auto& ref : info.at("info").at("externalRefs").items()) {
                    std::string rp = std::filesystem::path(rec.path).parent_path().generic_string() + "/" + ref.asString();
                    if (!proj->assets().findByPath(rp)) {
                        Json o = Json::object(); o.set("asset", Json(rec.path)); o.set("missing", Json(ref.asString())); arr.push(std::move(o));
                    }
                }
            }
            Json j = okJson(); j.set("missing", std::move(arr)); return j;
        }
    }

    // ---------------- المشهد والتحديد
    if (cmd == "hierarchy") return hierarchyJson(s_);
    if (cmd == "select") {
        Guid id;
        if (!getGuid(a, "id", id) || !s_.scene().findById(id)) return errJson("الكائن غير موجود");
        ed.select(id, a.at("additive").asBool(false));
        return okJson();
    }
    if (cmd == "clearSelection") { ed.clearSelection(); return okJson(); }
    if (cmd == "create") {
        Guid parent;
        if (a.has("parent") && !a.at("parent").asString().empty() && !getGuid(a, "parent", parent)) return errJson("معرّف الأب غير صالح");
        Result r = ed.createObject(a.at("name").asString("GameObject"), parent);
        Json j = fromResult(r);
        if (r && ed.primary()) j.set("id", Json(ed.primary()->id().toString()));
        return j;
    }
    if (cmd == "delete") return fromResult(ed.deleteSelection());
    if (cmd == "duplicate") return fromResult(ed.duplicateSelection());
    if (cmd == "rename") { Guid id; if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح"); return fromResult(ed.rename(id, a.at("name").asString())); }
    if (cmd == "setActive") { Guid id; if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح"); return fromResult(ed.setActive(id, a.at("active").asBool(true))); }
    if (cmd == "reparent") {
        Guid id, np;
        if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح");
        if (!a.at("parent").asString().empty() && !getGuid(a, "parent", np)) return errJson("معرّف الأب غير صالح");
        return fromResult(ed.reparent(id, np, a.at("index").asInt(-1)));
    }
    if (cmd == "undo") return ed.undo() ? okJson() : errJson("لا شيء للتراجع عنه");
    if (cmd == "redo") return ed.redo() ? okJson() : errJson("لا شيء للإعادة");

    // ---------------- Inspector
    if (cmd == "inspector") {
        Guid id;
        if (!getGuid(a, "id", id)) { if (!ed.primary()) return errJson("لا يوجد كائن محدد"); id = ed.primary()->id(); }
        return inspectorJson(s_, id);
    }
    if (cmd == "setTransform") {
        Guid id;
        if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح");
        GameObject* g = s_.scene().findById(id);
        if (!g) return errJson("الكائن غير موجود");
        Transform t = g->transform;
        Vec3 v;
        if (a.has("position")) { if (!numArray3(a.at("position"), v)) return errJson("الموضع غير صالح"); t.position = v; }
        if (a.has("rotationEuler")) { if (!numArray3(a.at("rotationEuler"), v)) return errJson("الدوران غير صالح"); t.rotation = Quat::fromEulerDeg(v); }
        if (a.has("scale")) { if (!numArray3(a.at("scale"), v)) return errJson("المقياس غير صالح"); t.scale = v; }
        return fromResult(ed.setTransform(id, t));
    }
    if (cmd == "setComponent") {
        Guid id;
        if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح");
        return fromResult(ed.setComponentData(id, static_cast<size_t>(std::max(0, a.at("index").asInt(-1))), a.at("data")));
    }
    if (cmd == "addComponent") { Guid id; if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح"); return fromResult(ed.addComponent(id, a.at("type").asString())); }
    if (cmd == "removeComponent") { Guid id; if (!getGuid(a, "id", id)) return errJson("معرّف غير صالح"); return fromResult(ed.removeComponent(id, static_cast<size_t>(std::max(0, a.at("index").asInt(-1))))); }

    // ---------------- الأدوات والكاميرا
    if (cmd == "setTool") {
        Tool t = toolFromName(a.at("tool").asString());
        if (t == Tool::None) return errJson("أداة غير معروفة");
        ed.tool = t;
        return okJson();
    }
    if (cmd == "setSnap") {
        ed.snapEnabled = a.at("enabled").asBool(false);
        auto setStep = [&](const char* k, float& dst) { if (a.has(k) && a.at(k).asFloat() > 0) dst = a.at(k).asFloat(); };
        setStep("move", ed.moveSnap); setStep("rotate", ed.rotateSnap); setStep("scale", ed.scaleSnap);
        return okJson();
    }
    if (cmd == "camera.orbit") { ed.camera.orbit(a.at("dx").asFloat(), a.at("dy").asFloat()); return okJson(); }
    if (cmd == "camera.pan") { ed.camera.pan(a.at("dx").asFloat(), a.at("dy").asFloat(), a.at("h").asFloat(1)); return okJson(); }
    if (cmd == "camera.zoom") { ed.camera.zoom(a.at("scale").asFloat(1)); return okJson(); }
    if (cmd == "camera.focus") { ed.focusSelection(); return okJson(); }

    // ---------------- لمس Scene View
    if (cmd == "gizmo.begin") return ed.gizmoBegin(a.at("x").asFloat(), a.at("y").asFloat(), a.at("w").asFloat(1), a.at("h").asFloat(1)) ? okJson() : errJson("لا مقبض هنا");
    if (cmd == "gizmo.drag") { ed.gizmoDrag(a.at("x").asFloat(), a.at("y").asFloat(), a.at("w").asFloat(1), a.at("h").asFloat(1)); return okJson(); }
    if (cmd == "gizmo.end") { ed.gizmoEnd(); return okJson(); }
    if (cmd == "pick") {
        GameObject* g = ed.pick(a.at("x").asFloat(), a.at("y").asFloat(), a.at("w").asFloat(1), a.at("h").asFloat(1));
        if (g) ed.select(g->id(), a.at("additive").asBool(false));
        else if (!a.at("additive").asBool(false)) ed.clearSelection();
        Json j = okJson();
        j.set("id", Json(g ? g->id().toString() : std::string()));
        return j;
    }

    // ---------------- Console
    if (cmd == "console") {
        Json arr = Json::array();
        auto h = Log::history();
        size_t from = h.size() > 200 ? h.size() - 200 : 0;
        for (size_t i = from; i < h.size(); ++i) {
            Json o = Json::object();
            o.set("level", Json(h[i].level == LogLevel::Error ? "error" : (h[i].level == LogLevel::Warning ? "warning" : "info")));
            o.set("message", Json(h[i].message));
            arr.push(std::move(o));
        }
        Json j = okJson();
        j.set("entries", std::move(arr));
        return j;
    }
    if (cmd == "console.clear") { Log::clear(); return okJson(); }

    // ---------------- التخطيط
    if (cmd == "layout.get") { Json j = okJson(); j.set("layout", s_.layout().toJson()); return j; }
    auto layoutOp = [&](Result r) { if (r) s_.saveLayout(); return fromResult(r); };
    if (cmd == "layout.setSceneFraction") return layoutOp(s_.layout().setSceneFraction(a.at("value").asFloat(-1)));
    if (cmd == "layout.setVisible") return layoutOp(s_.layout().setVisible(a.at("id").asString(), a.at("visible").asBool(true)));
    if (cmd == "layout.moveTab") return layoutOp(s_.layout().moveTab(a.at("id").asString(), a.at("order").asInt(0)));
    if (cmd == "layout.setLanguage") return layoutOp(s_.layout().setLanguage(a.at("language").asString()));
    if (cmd == "layout.setActive") return layoutOp(s_.layout().setActive(a.at("id").asString()));
    if (cmd == "layout.setTheme") { s_.layout().darkTheme = a.at("dark").asBool(true); return layoutOp(Result::Ok()); }
    if (cmd == "layout.reset") { s_.layout() = EditorLayout::defaults(); return layoutOp(Result::Ok()); }

    return errJson("أمر غير معروف: " + cmd);
}

}  // namespace hind
