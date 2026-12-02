#include "GameUpdater.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUpdateSelectionTest,"SimPlaneur.Updates.ReleaseSelection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FUpdateSelectionTest::RunTest(const FString&)
{
    TestTrue(TEXT("Numeric version ordering"),FGameUpdater::Newer(TEXT("v0.5.10"),TEXT("0.5.9")));
    TestTrue(TEXT("Maintenance revision follows base"),FGameUpdater::Newer(TEXT("v0.5.10-b"),TEXT("0.5.10")));
    TestTrue(TEXT("Next maintenance revision"),FGameUpdater::Newer(TEXT("v0.5.10-c"),TEXT("0.5.10-b")));
    TestTrue(TEXT("Future numbered version follows any revision"),FGameUpdater::Newer(TEXT("v0.5.11"),TEXT("0.5.10-z")));
    TestFalse(TEXT("No revision downgrade"),FGameUpdater::Newer(TEXT("0.5.10"),TEXT("0.5.10-b")));
    TestFalse(TEXT("No repeated revision"),FGameUpdater::Newer(TEXT("0.5.10-b"),TEXT("0.5.10-b")));
    for(const TCHAR* Invalid:{TEXT("0.5.10-"),TEXT("0.5.10-beta"),TEXT("0.5.10-B"),TEXT("0.5.10-b/../evil"),TEXT("0.5.10.1")})
        TestFalse(TEXT("Reject unsupported suffix or path"),FGameUpdater::Newer(Invalid,TEXT("0.5.9")));
    TestFalse(TEXT("No downgrade"),FGameUpdater::Newer(TEXT("0.5.6"),TEXT("0.5.7")));
    TestFalse(TEXT("No same-version installation"),FGameUpdater::Newer(TEXT("v0.5.7"),TEXT("0.5.7")));
    TestFalse(TEXT("Reject version path traversal"),FGameUpdater::Newer(TEXT("v1.2.3/../evil"),TEXT("0.5.7")));
    const FString Json=TEXT(R"([{"tag_name":"v0.5.8","draft":false,"prerelease":true,"body":"Tutoriel","assets":[{"name":"CaPlaneRC-0.5.8-Windows-Setup.exe","state":"uploaded","size":1234,"digest":"sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","browser_download_url":"https://github.com/Freyr86/ca-plane-rc/releases/download/v0.5.8/CaPlaneRC-0.5.8-Windows-Setup.exe"}]}])");
    FGameRelease R;
    TestTrue(TEXT("Read beta metadata"),FGameUpdater::SelectRelease(Json,TEXT("0.5.7"),R));
    TestEqual(TEXT("Select published beta installer"),R.Version,FString(TEXT("0.5.8")));
    const FString Hotfix=Json.Replace(TEXT("0.5.8"),TEXT("0.5.10-b"));
    FGameUpdater::SelectRelease(Hotfix,TEXT("0.5.10"),R);
    TestEqual(TEXT("Select suffix installer with matching URL and digest"),R.Version,FString(TEXT("0.5.10-b")));
    FGameUpdater::SelectRelease(Hotfix,TEXT("0.5.10-c"),R);
    TestTrue(TEXT("Release selection never downgrades a suffix"),R.Version.IsEmpty());
    FGameUpdater::SelectRelease(Json.Replace(TEXT("\"draft\":false"),TEXT("\"draft\":true")),TEXT("0.5.7"),R);
    TestTrue(TEXT("Never expose drafts"),R.Version.IsEmpty());
    FGameUpdater::SelectRelease(Json.Replace(TEXT("https://github.com/"),TEXT("https://evil.example/")),TEXT("0.5.7"),R);
    TestTrue(TEXT("Reject off-repository executable"),R.Version.IsEmpty());
    FGameUpdater::SelectRelease(Json.Replace(TEXT("sha256:"),TEXT("sha1:")),TEXT("0.5.7"),R);
    TestTrue(TEXT("Require checksum"),R.Version.IsEmpty());
    TestFalse(TEXT("Malformed server data is an error"),FGameUpdater::SelectRelease(TEXT("{}"),TEXT("0.5.7"),R));
    const FString History=TEXT("# Version 0.5.11\nNouvelle version.\n## Corrections\nCorrection courante.\n# Version 0.5.10\nAncienne version.");
    const FString CurrentNotes=FGameUpdater::NotesForVersion(History,TEXT("v0.5.11"));
    TestTrue(TEXT("Update notes retain the latest release and its feature headings"),CurrentNotes.Contains(TEXT("Correction courante.")));
    TestFalse(TEXT("Historical releases are excluded from update notes"),CurrentNotes.Contains(TEXT("0.5.10")));
    const FString Migration=TEXT("# v0.5.11\nNouveautés\n### Installation depuis 0.5.10\nInstructions\n## Corrections\nCorrectif actuel\n# v0.5.10\nAncien");
    const FString MigrationNotes=FGameUpdater::NotesForVersion(Migration,TEXT("0.5.11"));
    TestTrue(TEXT("Migration instructions mentioning a prior version are retained inside the current release"),MigrationNotes.Contains(TEXT("Instructions")) && MigrationNotes.Contains(TEXT("Correctif actuel")));
    TestFalse(TEXT("The previous top-level release is still omitted"),MigrationNotes.Contains(TEXT("Ancien")));
    TestEqual(TEXT("Plain release notes are preserved"),FGameUpdater::NotesForVersion(TEXT("Correctifs et nouveaux POI."),TEXT("0.5.11")),FString(TEXT("Correctifs et nouveaux POI.")));
    TestEqual(TEXT("Version heading inside a code block is not historical metadata"),
        FGameUpdater::NotesForVersion(TEXT("Exemple\n```\n# Version 0.5.9\n```"),TEXT("0.5.11")),FString(TEXT("Exemple\n```\n# Version 0.5.9\n```")));
    const FString OldFirst=TEXT("## v0.5.9\nAncien\n## v0.5.11\nActuel\n### Réglages\nÀ conserver");
    TestFalse(TEXT("Old-first changelogs still show only the selected version"),FGameUpdater::NotesForVersion(OldFirst,TEXT("0.5.11")).Contains(TEXT("Ancien")));
    const FString File=FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(),TEXT("update-hash-"),TEXT(".tmp"));
    FFileHelper::SaveStringToFile(TEXT("abc"),*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    TestEqual(TEXT("Streamed SHA256 known vector"),FGameUpdater::FileSha256(File),FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
    FFileHelper::SaveStringToFile(TEXT("abd"),*File,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    TestNotEqual(TEXT("Tampering changes digest"),FGameUpdater::FileSha256(File),FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
    IFileManager::Get().Delete(*File);
    return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(FPublishedUpdateWait,FAutomationTestBase*,Test,double,Started,FString,OriginalVersion);
bool FPublishedUpdateWait::Update()
{
    auto U=FGameUpdater::Get(); using S=FGameUpdater::EState;
    if(U->State==S::Available) {U->Download();return false;}
    if(U->State==S::Ready)
    {
        Test->TestTrue(TEXT("Published installer downloaded and SHA256 verified"),U->Received.Load()>0);
        U->Install(); Test->TestEqual(TEXT("Editor cannot execute an installer"),int32(U->State),int32(S::Ready));
        U->InstalledVersion=OriginalVersion; return true;
    }
    if(U->State==S::Error || FPlatformTime::Seconds()-Started>300)
    {Test->AddError(U->Status);U->InstalledVersion=OriginalVersion;return true;}
    return false;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPublishedUpdateTest,"SimPlaneur.Updates.PublishedDownload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPublishedUpdateTest::RunTest(const FString&)
{
    if(!FParse::Param(FCommandLine::Get(),TEXT("UpdateDownloadProof")))
    {AddInfo(TEXT("Network/download proof is opt-in: -UpdateDownloadProof"));return true;}
    auto U=FGameUpdater::Get(); const FString Original=U->InstalledVersion;
    U->InstalledVersion=TEXT("0.0.0"); U->Check();
    ADD_LATENT_AUTOMATION_COMMAND(FPublishedUpdateWait(this,FPlatformTime::Seconds(),Original));
    return true;
}
#endif
