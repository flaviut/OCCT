#include <BRepPrimAPI_MakeBox.hxx>
#include <TDocStd_Document.hxx>
#include <TopExp_Explorer.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <chrono>
#include <cstdio>

using Clock = std::chrono::steady_clock;

int main()
{
  XCAFDoc_ShapeTool::SetAutoNaming(false);
  const TopoDS_Shape foreign = TopExp_Explorer(BRepPrimAPI_MakeBox(1, 2, 3).Shape(), TopAbs_FACE).Current();
  for (int n : {250, 500, 1000, 2000, 4000}) {
    occ::handle<TDocStd_Document> doc = new TDocStd_Document("BinXCAF");
    auto tool = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
    TopoDS_Shape part, first;
    TDF_Label owner;
    for (int i = 0; i < n; ++i) {
      part = BRepPrimAPI_MakeBox(1, 2, 3).Shape();
      owner = tool->AddShape(part, false);
      if (i == 0) first = TopExp_Explorer(part, TopAbs_FACE).Current();
    }
    const TopoDS_Shape last = TopExp_Explorer(part, TopAbs_FACE).Current();
    TDF_Label label;
    if (!tool->Search(first, label) || !tool->Search(last, label) || label.Father() != owner
        || !tool->SearchUsingMap(last, label, false, true) || label.Father() != owner
        || tool->Search(foreign, label)) return 1;
    constexpr int reps = 5000;
    auto bench = [&](auto run, int expected) {
      auto start = Clock::now();
      int hits = 0;
      for (int i = 0; i < reps; ++i) hits += run();
      auto duration = std::chrono::duration<double, std::nano>(Clock::now() - start).count();
      if (hits != expected) std::abort();
      return duration / reps;
    };
    const auto root = bench([&] { return tool->Search(part, label); }, reps);
    const auto f = bench([&] { return tool->Search(first, label); }, reps);
    const auto l = bench([&] { return tool->Search(last, label); }, reps);
    const auto miss = bench([&] { return tool->Search(foreign, label); }, 0);
    const auto map = bench([&] { return tool->SearchUsingMap(last, label, false, true); }, reps);
    const auto top = bench([&] { return tool->FindShape(last, label, false); }, 0);
    const auto main = bench([&] { return tool->FindMainShape(last) == owner; }, reps);
    const auto fresh = bench([&] {
      return tool->FindShape(foreign, label, false);
    }, 0);
    std::printf("%4d root %7.0f first %7.0f last %7.0f miss %7.0f map %7.0f top %7.0f owner %7.0f top miss %7.0f ns/call\n", n, root, f, l, miss, map, top, main, fresh);
  }
}
