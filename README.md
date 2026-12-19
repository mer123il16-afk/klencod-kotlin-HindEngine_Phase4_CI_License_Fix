# HIND ENGINE
**HIND GAME STUDIO — المطوّر: Mohanad Al-Aidi**

محرك ألعاب أندرويد أصلي (C++17 + Kotlin + JNI). الإصدار الحالي: **0.4.0-phase4 — المرحلة 4 من 15**.

## ما الموجود فعلاً في المرحلة 1
| الوحدة | الملفات | الوظيفة |
|---|---|---|
| الرياضيات | `Math.h` | Vec3 / Quat / Mat4 (TRS، قلب، تفكيك) |
| JSON | `Json.*` | محلل صارم يحدّ العمق ويرفض المشوّه |
| المعرّفات | `Ids.*` | Guid 128-بت ثابت |
| الملفات الآمنة | `FileSystem.*` | منع Path Traversal والروابط الرمزية، كتابة ذرّية + `.bak`، تجزئة |
| المشهد | `Scene.*`, `GameObject.h` | Hierarchy، أب/ابن بلا حلقات، نسخ عميق، حفظ/فتح JSON مع التحقق |
| المكوّنات | `Component.*` | Camera, Light, Rigidbody, BoxCollider, MeshRenderer + حفظ المكوّنات المجهولة كما هي |
| قاعدة الأصول | `AssetDatabase.*` | `.meta` بمعرّف ثابت، كشف جديد/معدّل/محذوف/منقول، اعتماديات، إعدادات استيراد |
| المشروع | `Project.*` | إنشاء/فتح، قفل جلسة، حفظ ذرّي، حفظ تلقائي واسترداد بعد الانهيار |
| الجلسة + JNI | `EngineSession.*`, `jni_bridge.cpp` | ما تستدعيه واجهة أندرويد |

## المرحلة 2: المحرر وScene Editor
| الوحدة | الوظيفة |
|---|---|
| `editor/Command.*` | Undo/Redo لكل العمليات (إنشاء، حذف شجرة، نسخ، إعادة تسمية، تفعيل، تغيير الأب، تحويل، مكوّنات)، تتبّع «غير محفوظ» |
| `editor/Editor.*` | التحديد، الأدوات، الالتقاط بالنقر (Picking)، سحب Gizmo للتحريك/التدوير/التكبير مع Snap |
| `editor/EditorCamera.*` | Orbit وPan وPinch-Zoom وFocus |
| `editor/SceneViewRender.*` | شبكة، مجسمات سلكية، علامات الكاميرا/الإضاءة، مقابض Gizmo (خطوط مقصوصة عند مستوى القص) |
| `editor/Layout.*` | تخطيط اللوحات (إخفاء/ترتيب/حجم المشهد)، اللغة العربية/الإنجليزية، المظهر؛ يُحفظ في `ProjectSettings/EditorLayout.json` |
| `editor/EditorApi.*` | واجهة أوامر JSON موحدة بين الواجهة والنواة (مختبرة بالكامل) |
| واجهة Kotlin | شريط أدوات، Scene View باللمس، Hierarchy، Inspector يولّد حقوله من بيانات المكوّن، Project، Console، فاصل قابل للسحب |

اللوحات الموجودة فعلاً: Scene / Hierarchy / Inspector / Project / Console. لوحات Game وAnimation وAnimator وProfiler وBuild تُضاف مع أنظمتها (المراحل 8، 12، 13، 15) ولا توجد أزرار وهمية لها.

## المرحلة 3: IMPORT PROJECT ومستورِدات الأصول
| الوحدة | الوظيفة |
|---|---|
| `import/Zip.*` | فك ZIP آمن: يرفض الأرشيف كله عند `..` أو مسار مطلق أو NUL أو أسماء مكررة أو تعارض ملف/مجلد أو قنبلة ضغط أو Zip64؛ يتجاوز الروابط الرمزية والمشفّر؛ فك متدفق مع فحص CRC والحجم الفعلي؛ ملف مؤقت ثم إعادة تسمية |
| `import/MeshIO.*` | محمّلات OBJ / STL (نصي وثنائي) / PLY / GLB / glTF مع تحقق صارم، وصيغة التشغيل المحوّلة `.hmesh` (مع CRC) |
| `import/Probes.*` | قراءة ترويسات الصور (PNG/JPEG/BMP/TGA/WebP) والصوت (WAV/FLAC/OGG/MP3) مع حدود منطقية للأبعاد |
| `import/ImportManager.*` | التحليل قبل الاستيراد، الاستيراد الذرّي إلى `Assets/Imported/<الاسم>` (لا يكتب فوق شيء أبداً)، التحويل والكاش `Library/Converted` و`Library/ImportInfo` (يتخطى غير المتغيّر)، حالات صادقة |
| أوامر `EditorApi` | `import.analyze` `import.run` `import.cancel` `assets.preview` `assets.reimport` `assets.missingRefs` |
| واجهة Kotlin | زر **IMPORT PROJECT** (منتقي ملفات النظام) + استيراد من مسار (مجلد/ملف) + شاشة التحليل + اختيار عناصر + تقرير |

الحالات: ناجح / جزئي / يحتاج تحويلاً / غير مدعوم / فشل. FBX وDAE ومشاهد Unity وPrefab والخامات وC# تُحفظ كأصول خام وتُعلَّم «يحتاج تحويلاً» (التحويل في المرحلة 4)، ولا يُنفَّذ أي كود.

## المرحلة 4: الهجرة من Unity
| الوحدة | الوظيفة |
|---|---|
| `import/UnityPackage.*` | فك `.unitypackage` (tar.gz) بأمان: لا يقبل إلا `<32hex>/asset|asset.meta|pathname`، يتحقق من كل مسار (تحت `Assets/` فقط)، يتجاهل الروابط الرمزية، حدود حجم ونسبة ضغط، ولا يكتب شيئاً عند الفشل |
| `import/UnityYaml.*` | محلّل YAML نصي لصيغة Unity (`.unity .prefab .mat .meta .asset`): مستندات `--- !u!ID &fileID`، خرائط/قوائم/Flow، نصوص متعددة الأسطر، حدّ عمق ومستندات؛ يرفض الصيغة الثنائية مع شرح «Force Text» |
| `import/UnityConvert.*` | خامة Unity ← `.hmat` (Standard وأسماء URP Lit)، مشهد `.unity` ← `.hscene` (تسلسل، Transform، Camera، Light، MeshFilter+MeshRenderer، Rigidbody، BoxCollider)، وتحليل C# نصياً |
| `ImportManager` | خريطة GUID من ملفات `.meta` (`Library/UnityGuidMap`)، تحويل الخامات ثم المشاهد مع ربط المراجع بمعرّفات HIND، تحليل C# **بلا تنفيذ** وتنبيهات APIs الحساسة |

ما لا يُحوَّل يُحفظ كبيانات خام (`Unity.<Component>`) ويُعلَّم «جزئي»، فلا يضيع شيء ولا يُدّعى عمله. السكربتات C# تُحلَّل فقط (الأصناف، دوال دورة الحياة، الحقول، APIs خطرة).

## ما ليس موجوداً بعد (لن نتظاهر بغيره)
Renderer/PBR، الفيزياء، الأنيميشن، Lua، Prefab وAnimator وTerrain من Unity (المراحل 6/8/11)، محوّل FBX/DAE، تحويل C# إلى Lua (المرحلة 9)، التصدير إلى APK للألعاب. هذه المراحل 2–15.
Scene View الحالي سلكي (خطوط) للتحرير؛ العرض الواقعي PBR في المرحلة 5. أزرار Play/Pause/Stop تأتي في المرحلة 12.

## التشغيل والاختبار على أي جهاز لينكس/ماك (أو Termux)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/tests/hind_tests
```

## بناء APK من الهاتف (بدون كمبيوتر)
1. ارفع مجلد المشروع كاملاً إلى مستودع GitHub.
2. تبويب **Actions** ← **Build HIND ENGINE** ← **Run workflow**.
3. بعد النجاح نزّل الملف `HindEngine-debug-apk` من الـ Artifacts.

> **تنبيه صريح:** سير عمل البناء مكتوب لكنه **لم يُشغَّل بعد** (بيئتي لا تحتوي Android SDK/NDK). النواة C++ مختبرة بالكامل؛ أما حزمة Gradle/JNI/Kotlin فلم تُبنَ. أرسل لي أي خطأ يظهر في Actions وأصلحه فوراً.

## الهيكل
```
engine/      نواة C++ (مكتبة ساكنة، لا تعتمد على أندرويد)
tests/       اختبارات الوحدة والتكامل
android/     مشروع Gradle + JNI + واجهة Kotlin
docs/        التقارير والمعمارية
.github/     GitHub Actions
```
