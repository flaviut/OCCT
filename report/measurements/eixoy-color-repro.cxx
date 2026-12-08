#include <NCollection_Map.hxx>
#include <Quantity_ColorRGBA.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <TDF_ChildIterator.hxx>
#include <TDocStd_Document.hxx>
#include <TopExp_Explorer.hxx>
#include <NCollection_IndexedMap.hxx>
#include <TopTools_ShapeMapHasher.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>

#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <vector>

using Clock = std::chrono::steady_clock;
using Labels = NCollection_Sequence<TDF_Label>;

static void timeSince(const char* name, Clock::time_point start)
{
  std::cout << name << "_s=" << std::chrono::duration<double>(Clock::now() - start).count()
            << std::endl;
}

struct Faces
{
  std::vector<TopoDS_Shape> all;
  NCollection_Map<TDF_Label> definitions;
  size_t occurrences = 0;
  size_t compounds = 0;

  // Walk component references, but use definition geometry before placement.
  void add(const TDF_Label& label)
  {
    TDF_Label ref;
    if (XCAFDoc_ShapeTool::GetReferredShape(label, ref))
    {
      add(ref);
      return;
    }
    Labels children;
    if (XCAFDoc_ShapeTool::GetComponents(label, children))
    {
      for (const TDF_Label& child : children)
        add(child);
      return;
    }
    const TopoDS_Shape shape = XCAFDoc_ShapeTool::GetShape(label);
    if (shape.IsNull())
      return;
    ++occurrences;
    compounds += shape.ShapeType() == TopAbs_COMPOUND;
    definitions.Add(label);
    for (TopExp_Explorer it(shape, TopAbs_FACE); it.More(); it.Next())
      all.push_back(it.Current());
  }
};

struct Counts
{
  size_t calls = 0;
  std::array<size_t, 4> hits{}; // Gen, Surf, Curv, none.

  template <class Key>
  unsigned get(XCAFDoc_ColorTool& tool, const Key& key, Quantity_ColorRGBA& color)
  {
    unsigned i = 0;
    for (auto type : {XCAFDoc_ColorGen, XCAFDoc_ColorSurf, XCAFDoc_ColorCurv})
    {
      ++calls;
      if (tool.GetColor(key, type, color))
        break;
      ++i;
    }
    ++hits[i];
    return i;
  }

  void print(const char* name) const
  {
    std::cout << name << "_calls=" << calls << " gen=" << hits[0] << " surf=" << hits[1]
              << " curv=" << hits[2] << " none=" << hits[3] << '\n';
  }
};

static size_t labelCount(const TDF_Label& root)
{
  size_t count = 0;
  for (TDF_ChildIterator it(root, true); it.More(); it.Next())
    ++count;
  return count;
}

int main(int argc, char** argv)
{
  if (argc != 3)
  {
    std::cerr << "Usage: repro file.step max_faces (0 = all)\n";
    return 2;
  }
  const size_t cap = std::stoul(argv[2]);
  std::cout << std::fixed << std::setprecision(9);

  auto app = XCAFApp_Application::GetApplication();
  Handle(TDocStd_Document) doc;
  app->NewDocument("BinXCAF", doc);
  STEPCAFControl_Reader reader;
  reader.SetColorMode(true);
  reader.SetNameMode(true);
  reader.SetLayerMode(true);
  reader.SetSHUOMode(true);

  auto start = Clock::now();
  if (reader.ReadFile(argv[1]) != IFSelect_RetDone)
    return 3;
  timeSince("read", start);
  start = Clock::now();
  if (!reader.Transfer(doc))
    return 4;
  timeSince("transfer", start);

  auto shapeTool = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
  auto colorTool = XCAFDoc_DocumentTool::ColorTool(doc->Main());
  Labels roots, shapes;
  shapeTool->GetFreeShapes(roots);
  shapeTool->GetShapes(shapes);
  Faces faces;
  for (const TDF_Label& root : roots)
    faces.add(root);
  const size_t total = faces.all.size();
  if (total == 0)
    return 5;

  // Midpoints of equal intervals over face occurrences, not just the first part.
  const size_t n = cap == 0 ? total : std::min(cap, total);
  std::vector<TopoDS_Shape> sample;
  NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher> unique;
  size_t located = 0;
  for (size_t i = 0; i < n; ++i)
  {
    const auto& face = faces.all[(2 * i + 1) * total / (2 * n)];
    sample.push_back(face);
    unique.Add(face);
    located += !face.Location().IsIdentity();
  }
  const auto labelsBefore = labelCount(shapeTool->BaseLabel());
  std::cout << "free_roots=" << roots.Length() << " top_level=" << shapes.Length()
            << " definitions=" << faces.definitions.Extent() << " leaf_occurrences=" << faces.occurrences
            << " compound_occurrences=" << faces.compounds << " face_occurrences=" << total << '\n'
            << "sample=" << n << " unique_sample=" << unique.Extent() << " located_sample=" << located
            << std::endl;

  Counts legacy;
  std::vector<unsigned> expectedType(n);
  std::vector<Quantity_ColorRGBA> expectedColor(n);
  start = Clock::now();
  for (size_t i = 0; i < n; ++i)
    expectedType[i] = legacy.get(*colorTool, sample[i], expectedColor[i]);
  timeSince("legacy_shape_getcolor", start);
  legacy.print("legacy");
  const auto labelsAfterLegacy = labelCount(shapeTool->BaseLabel());

  // Time the same number of Search calls as the legacy loop, without color lookup.
  std::vector<TDF_Label> resolved(n);
  size_t found = 0;
  start = Clock::now();
  for (size_t i = 0; i < n; ++i)
  {
    const unsigned calls = std::min(expectedType[i] + 1, 3u);
    for (unsigned j = 0; j < calls; ++j)
    {
      TDF_Label label;
      if (shapeTool->Search(sample[i], label))
      {
        ++found;
        resolved[i] = label;
      }
    }
  }
  timeSince("search_only", start);
  std::cout << "search_calls=" << legacy.calls << " search_found=" << found
            << " labels_before=" << labelsBefore << " labels_after_legacy=" << labelsAfterLegacy
            << " labels_after_search=" << labelCount(shapeTool->BaseLabel()) << '\n';

  Counts byLabel;
  size_t mismatches = 0;
  start = Clock::now();
  for (size_t i = 0; i < n; ++i)
  {
    Quantity_ColorRGBA color;
    const unsigned type = byLabel.get(*colorTool, resolved[i], color);
    mismatches += type != expectedType[i] || (type != 3 && color != expectedColor[i]);
  }
  timeSince("label_getcolor_and_compare", start);
  byLabel.print("by_label");
  std::cout << "color_mismatches=" << mismatches << '\n';

  size_t topFound = 0;
  start = Clock::now();
  for (const auto& face : sample)
    topFound += !shapeTool->FindShape(face, false).IsNull();
  timeSince("find_shape_once_per_face", start);
  size_t mainFound = 0;
  start = Clock::now();
  for (const auto& face : sample)
    mainFound += !shapeTool->FindMainShape(face).IsNull();
  timeSince("find_main_shape_once_per_face", start);
  std::cout << "find_shape_hits=" << topFound << " find_main_shape_hits=" << mainFound << '\n';

  return mismatches == 0 ? 0 : 6;
}
