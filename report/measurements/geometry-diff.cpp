#include <BinTools.hxx>
#include <BRep_TEdge.hxx>
#include <BRep_TFace.hxx>
#include <BRep_TVertex.hxx>
#include <TopoDS_Iterator.hxx>
#include <NCollection_IndexedMap.hxx>
#include <TopTools_ShapeMapHasher.hxx>

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

using ShapeIndex = NCollection_IndexedMap<TopoDS_Shape, TopTools_ShapeMapHasher>;

static void collect(const TopoDS_Shape& shape, ShapeIndex& shapes)
{
  auto key = shape;
  key.Location(TopLoc_Location());
  if (shapes.Contains(key))
    return;
  shapes.Add(key);
  for (TopoDS_Iterator it(key, false, false); it.More(); it.Next())
    collect(it.Value(), shapes);
}

static double tol(const TopoDS_Shape& s)
{
  switch (s.ShapeType())
  {
    case TopAbs_VERTEX: return static_cast<const BRep_TVertex&>(*s.TShape()).Tolerance();
    case TopAbs_EDGE: return static_cast<const BRep_TEdge&>(*s.TShape()).Tolerance();
    case TopAbs_FACE: return static_cast<const BRep_TFace&>(*s.TShape()).Tolerance();
    default: return 0.;
  }
}

static void clearTol(const TopoDS_Shape& s)
{
  switch (s.ShapeType())
  {
    case TopAbs_VERTEX: static_cast<BRep_TVertex&>(*s.TShape()).Tolerance(1.e-7); break;
    case TopAbs_EDGE: static_cast<BRep_TEdge&>(*s.TShape()).Tolerance(1.e-7); break;
    case TopAbs_FACE: static_cast<BRep_TFace&>(*s.TShape()).Tolerance(1.e-7); break;
    default: break;
  }
}

int main(int argc, char** argv)
{
  if (argc != 4)
    return 2;
  TopoDS_Shape a, b;
  if (!BinTools::Read(a, argv[1]) || !BinTools::Read(b, argv[2]))
    return 3;
  ShapeIndex as, bs;
  collect(a, as);
  collect(b, bs);
  std::cout << "distinct shapes: " << as.Extent() << ", " << bs.Extent() << '\n';
  int lower = 0, higher = 0;
  double maxLower = 0., maxHigher = 0., largestRatio = 1., smallestRatio = 1.;
  std::ofstream changes(std::string(argv[3]) + ".tolerances");
  changes << std::setprecision(17);
  for (int i = 1; i <= as.Extent() && i <= bs.Extent(); ++i)
  {
    auto ta = tol(as(i)), tb = tol(bs(i));
    if (ta != tb)
      changes << i << ' ' << as(i).ShapeType() << ' ' << bs(i).ShapeType() << ' ' << ta << ' ' << tb << '\n';
    lower += tb < ta;
    higher += tb > ta;
    maxLower = std::max(maxLower, ta - tb);
    maxHigher = std::max(maxHigher, tb - ta);
    if (ta > 0.)
    {
      largestRatio = std::max(largestRatio, tb / ta);
      smallestRatio = std::min(smallestRatio, tb / ta);
    }
  }
  std::cout << "decreased: " << lower << " (max " << maxLower << ", ratio " << smallestRatio << "), increased: "
            << higher << " (max " << maxHigher << ", ratio " << largestRatio << ")\n";
  if (maxLower > 1.e-10 || maxHigher > 1.e-10)
    return 4;
  for (const auto& shape : as) clearTol(shape);
  for (const auto& shape : bs) clearTol(shape);
  return !BinTools::Write(a, (std::string(argv[3]) + ".old").c_str(), false, false, BinTools_FormatVersion_CURRENT)
      || !BinTools::Write(b, (std::string(argv[3]) + ".new").c_str(), false, false, BinTools_FormatVersion_CURRENT);
}
