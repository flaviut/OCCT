#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>

class TopoDS_Shape;
class TDF_Label;
class XCAFDoc_ShapeTool {
public:
  bool Search(const TopoDS_Shape&, TDF_Label&, bool, bool, bool) const;
};

namespace {
using Clock = std::chrono::steady_clock;
thread_local unsigned long calls = 0;
thread_local Clock::duration elapsed{};
}

bool XCAFDoc_ShapeTool::Search(const TopoDS_Shape& s, TDF_Label& l, bool i, bool c, bool u) const
{
  using Fn = bool (*)(const XCAFDoc_ShapeTool*, const TopoDS_Shape&, TDF_Label&, bool, bool, bool);
  static auto real = reinterpret_cast<Fn>(dlsym(
      dlopen(std::getenv("REPRO_TKXCAF"), RTLD_LAZY | RTLD_NOLOAD),
      "_ZNK17XCAFDoc_ShapeTool6SearchERK12TopoDS_ShapeR9TDF_Labelbbb"));
  if (!real) {
    std::fprintf(stderr, "%s\n", dlerror());
    std::abort();
  }
  const auto start = Clock::now();
  const bool result = real(this, s, l, i, c, u);
  elapsed += Clock::now() - start;
  ++calls;
  return result;
}

extern "C" void report_search()
{
  std::fprintf(stderr, "main_thread_search_calls=%lu search=%.6fs\n", calls,
               std::chrono::duration<double>(elapsed).count());
}
