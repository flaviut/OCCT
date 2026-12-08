#include <Interface_Check.hxx>
#include <Interface_CheckIterator.hxx>
#include <OSD_ThreadPool.hxx>
#include <STEPControl_Reader.hxx>
#include <StepData_StepModel.hxx>
#include <TCollection_HAsciiString.hxx>
#include <XSControl_WorkSession.hxx>

#include <fstream>
#include <iostream>

void printCheck(const occ::handle<Interface_Check>& theCheck)
{
  for (int i = 1; i <= theCheck->NbFails(); ++i)
  {
    std::cout << "F " << theCheck->Fail(i)->ToCString() << '\n';
  }
  for (int i = 1; i <= theCheck->NbWarnings(); ++i)
  {
    std::cout << "W " << theCheck->Warning(i)->ToCString() << '\n';
  }
}

int main(int argc, char** argv)
{
  if (argc != 3)
  {
    return 1;
  }
  const std::string aMode = argv[2];
  if (aMode == "serial")
  {
    OSD_ThreadPool::DefaultPool()->SetNbDefaultThreadsToLaunch(1);
  }
  STEPControl_Reader aReader;
  IFSelect_ReturnStatus aStatus;
  if (aMode == "stream")
  {
    std::ifstream aStream(argv[1], std::ios::binary);
    aStatus = aReader.ReadStream(argv[1], aStream);
  }
  else
  {
    aStatus = aReader.ReadFile(argv[1]);
  }
  std::cout << "status=" << aStatus << '\n';
  if (aStatus != IFSelect_RetDone)
  {
    return 0;
  }
  const auto aModel = aReader.StepModel();
  std::cout << "entities=" << aModel->NbEntities() << '\n';
  printCheck(aModel->GlobalCheck());
  auto aChecks = aReader.WS()->ModelCheckList(true);
  for (; aChecks.More(); aChecks.Next())
  {
    std::cout << aChecks.Number() << '\n';
    printCheck(aChecks.Value());
  }
}
