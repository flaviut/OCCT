#include <BinTools.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <Quantity_ColorRGBA.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <StepData_StepModel.hxx>
#include <TDF_ChildIterator.hxx>
#include <TDF_Tool.hxx>
#include <TDataStd_Name.hxx>
#include <TDocStd_Document.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

using Clock = std::chrono::steady_clock;

static double seconds(Clock::duration duration)
{
  return std::chrono::duration<double>(duration).count();
}

static void saveLabels(const occ::handle<TDocStd_Document>& doc, const std::string& path)
{
  std::ofstream file(path);
  file << std::hexfloat;
  const auto shapes = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
  const auto colors = XCAFDoc_DocumentTool::ColorTool(doc->Main());
  for (TDF_ChildIterator it(shapes->BaseLabel(), true); it.More(); it.Next())
  {
    const auto label = it.Value();
    TCollection_AsciiString entry;
    TDF_Tool::Entry(label, entry);
    file << entry.ToCString();
    TDF_Label ref;
    if (XCAFDoc_ShapeTool::GetReferredShape(label, ref))
    {
      TDF_Tool::Entry(ref, entry);
      file << " ref=" << entry.ToCString();
    }
    occ::handle<TDataStd_Name> name;
    if (label.FindAttribute(TDataStd_Name::GetID(), name))
    {
      file << " name=" << std::quoted(TCollection_AsciiString(name->Get()).ToCString());
    }
    const auto shape = XCAFDoc_ShapeTool::GetShape(label);
    if (!shape.IsNull())
    {
      file << " shape=" << int(shape.ShapeType()) << ',' << int(shape.Orientation());
      const auto trsf = shape.Location().Transformation();
      for (int i = 1; i <= 3; ++i)
        for (int j = 1; j <= 4; ++j)
          file << ',' << trsf.Value(i, j);
    }
    file << " visible=" << colors->IsVisible(label);
    for (auto type : {XCAFDoc_ColorGen, XCAFDoc_ColorSurf, XCAFDoc_ColorCurv})
    {
      Quantity_ColorRGBA color;
      if (colors->GetColor(label, type, color))
        file << " color=" << int(type) << ',' << color.GetRGB().Red() << ','
             << color.GetRGB().Green() << ',' << color.GetRGB().Blue() << ',' << color.Alpha();
    }
    file << '\n';
  }
}

int main(int argc, char** argv)
{
  if (argc != 3)
    return 2;

  auto app = XCAFApp_Application::GetApplication();
  occ::handle<TDocStd_Document> doc;
  app->NewDocument("BinXCAF", doc);
  STEPCAFControl_Reader reader;
  reader.SetColorMode(true);
  reader.SetNameMode(true);
  reader.SetLayerMode(true);
  reader.SetSHUOMode(true);
  occ::handle<StepData_StepModel> model = new StepData_StepModel;
  model->InternalParameters.InitFromStatic();
  model->SetSourceCodePage(Resource_FormatType_UTF8);

  const auto start = Clock::now();
  if (reader.ReadFile(argv[1], model->InternalParameters) != IFSelect_RetDone)
    return 3;
  const auto read = Clock::now();
  if (!reader.Transfer(doc))
    return 4;
  const auto done = Clock::now();

  std::cout << std::fixed << std::setprecision(6)
            << "read_s=" << seconds(read - start) << '\n'
            << "transfer_s=" << seconds(done - read) << '\n'
            << "primary_metric=" << seconds(done - start) << std::endl;

  const auto tool = XCAFDoc_DocumentTool::ShapeTool(doc->Main());
  const auto shape = tool->GetOneShape();
  if (shape.IsNull())
    return 5;
  const std::string stem = argv[2];
  if (!BinTools::Write(shape, (stem + ".brep").c_str(), false, false,
                       BinTools_FormatVersion_CURRENT))
    return 6;
  saveLabels(doc, stem + ".labels");
}
