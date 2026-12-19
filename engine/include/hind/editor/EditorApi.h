#pragma once
#include <string>
#include <vector>

#include <memory>

#include "hind/EngineSession.h"
#include "hind/import/ImportManager.h"

namespace hind {

// واجهة أوامر موحّدة (JSON → JSON) بين الواجهة الأمامية والمحرك.
// كل استدعاء يعيد {"ok":true,...} أو {"ok":false,"error":"رسالة عربية"}.
// تُختبر بالكامل على الحاسوب؛ JNI يمرّر النصوص فقط.
class EditorApi {
public:
    explicit EditorApi(EngineSession& s) : s_(s) {}
    std::string call(const std::string& cmd, const std::string& argsJson);
    Json call(const std::string& cmd, const Json& args);
    // خطوط Scene View للعرض (5 أرقام لكل خط)
    std::vector<float> renderLines(float w, float h);

private:
    ImportManager* importManager();  // يُعاد إنشاؤه عند تغيّر المشروع
    EngineSession& s_;
    std::unique_ptr<ImportManager> im_;
    Project* imProject_ = nullptr;
};

}  // namespace hind
