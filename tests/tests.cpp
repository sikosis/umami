#include "PackageManager.h"
#include "ProcessRunner.h"
#include "RepositoryPublisher.h"

#if 0 // Cookbook test dependencies
#include "Catalog.h"
#include "CatalogRefresh.h"
#include "InstalledState.h"
#include "Paths.h"
#include "RecipeManager.h"
#endif

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {

int sFailures = 0;
std::string sProgramPath;

void Check(bool condition, const std::string& message) {
	if (condition)
		return;
	std::cerr << "FAIL: " << message << '\n';
	++sFailures;
}
//---------------------------------------------------------------------------------------------------------------------------------//

bool WriteText(const std::filesystem::path& path, const std::string& contents) {
	std::ofstream output(path);
	output << contents;
	return output.good();
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestProcessOutput() {
	umami::ProcessRunner runner;
	umami::ProcessResult result = runner.Run({"/bin/echo", "umami"});
	Check(result.started, "echo should start");
	Check(result.exitCode == 0, "echo should exit successfully");
	Check(result.output == "umami\n", "echo output should be captured");
	Check(result.error.empty(), "echo should not produce a runner error");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestProcessFailure() {
	umami::ProcessRunner runner;
	umami::ProcessResult result = runner.Run({"/definitely/not/a/program"});
	Check(!result.started, "missing command should not start");
	Check(result.exitCode == -1, "missing command should not have an exit code");
	Check(!result.error.empty(), "missing command should report an error");

	result = runner.Run({});
	Check(!result.started, "empty command should not start");
	Check(result.error == "cannot run an empty command", "empty command should report a useful error");

	result = runner.Run({sProgramPath, "--return-failure"});
	Check(result.started, "test helper should start");
	Check(result.exitCode == 7, "non-zero process exit code should be preserved");
}
//---------------------------------------------------------------------------------------------------------------------------------//

#if 0 // Cookbook tests
void TestPaths() {
	std::filesystem::path home = std::filesystem::temp_directory_path()
		/ ("umami-tests-" + std::to_string(static_cast<long long>(getpid())));
	umami::AppPaths paths = umami::AppPaths::FromHome(home);
	Check(paths.catalogFile == home / "config/settings/umami/catalog.json", "catalog path should be under settings");
	Check(paths.stateFile == home / "config/settings/umami/installed.json", "state path should be under settings");
	Check(paths.recipeDirectory == home / "config/settings/umami/recipes", "recipe path should be under settings");

	std::string error;
	Check(paths.EnsureDirectories(error), "application directories should be created: " + error);
	Check(std::filesystem::is_directory(paths.settingsDirectory), "settings directory should exist");
	Check(std::filesystem::is_directory(paths.cacheDirectory), "cache directory should exist");
	Check(std::filesystem::is_directory(paths.recipeDirectory), "recipe directory should exist");
	std::error_code status;
	std::filesystem::remove_all(home, status);
	Check(!status, "test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestCatalogAndState() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-catalog-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::create_directories(directory, status);
	Check(!status, "catalog test directory should be created");

	std::filesystem::path catalogPath = directory / "catalog.json";
	const std::string catalogJson = R"({
  "version": 1,
  "apps": [{
    "id": "exampleapp",
    "name": "Example App",
    "description": "Example description",
    "provider": "github",
    "repo": "someone/exampleapp",
    "release_tag_pattern": "^v[0-9].*-exampleapp$",
    "asset_pattern": "^example-.*-{arch}\\.hpkg$",
    "package_name": "exampleapp",
    "channel": "stable",
    "checksum_asset": "{asset}.sha256"
  }]
})";
	Check(WriteText(catalogPath, catalogJson), "valid catalog fixture should be written");
	umami::Catalog catalog;
	std::string error;
	Check(catalog.Load(catalogPath, error), "valid catalog should load: " + error);
	const umami::CatalogEntry* catalogEntry = catalog.Find("exampleapp");
	Check(catalogEntry != nullptr, "catalog entry should be found by id");
	if (catalogEntry != nullptr) {
		Check(catalogEntry->packageName == "exampleapp", "package name should be parsed");
		Check(catalogEntry->releaseTagPattern == "^v[0-9].*-exampleapp$", "release tag pattern should be parsed");
	}

	std::filesystem::path statePath = directory / "installed.json";
	const std::string stateJson = R"({
  "version": 1,
  "installed": {
    "exampleapp": {
      "package_name": "exampleapp",
      "package_version": "1.2.0-1",
      "release_tag": "v1.2.0",
      "asset": "exampleapp-1.2.0-1-x86_64.hpkg",
      "sha256": "abc123",
      "scope": "user",
      "installed_at": "2026-10-14T21:40:00+10:00"
    }
  }
})";
	Check(WriteText(statePath, stateJson), "valid state fixture should be written");
	umami::InstalledState state;
	Check(state.Load(statePath, error), "valid state should load: " + error);
	const umami::InstalledEntry* installedEntry = state.Find("exampleapp");
	Check(installedEntry != nullptr, "installed entry should be found by id");
	if (installedEntry != nullptr)
		Check(installedEntry->packageVersion == "1.2.0-1", "installed version should be parsed");

	Check(WriteText(catalogPath, "{\"version\":1,\"apps\":[{\"id\":\"broken\"}]}"),
		"invalid catalog fixture should be written");
	Check(!catalog.Load(catalogPath, error), "catalog with missing fields should fail");
	Check(error.find("catalog app 1") != std::string::npos, "catalog error should identify the failing entry");

	std::filesystem::remove_all(directory, status);
	Check(!status, "catalog test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestDownloadedCatalogInstallation() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-refresh-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::create_directories(directory, status);
	Check(!status, "refresh test directory should be created");

	std::filesystem::path catalogPath = directory / "catalog.json";
	std::filesystem::path downloadedPath = directory / "catalog.json.download";
	const std::string originalCatalog = R"({"version":1,"apps":[]})";
	const std::string replacementCatalog = R"({
  "version": 1,
  "apps": [{
    "id": "replacement",
    "name": "Replacement",
    "description": "Replacement catalog entry",
    "provider": "github",
    "repo": "someone/replacement",
    "asset_pattern": "^replacement-.*-{arch}\\.hpkg$",
    "package_name": "replacement",
    "channel": "stable"
  }]
})";
	Check(WriteText(catalogPath, originalCatalog), "original catalog fixture should be written");
	Check(WriteText(downloadedPath, replacementCatalog), "downloaded catalog fixture should be written");
	std::string error;
	Check(umami::InstallDownloadedCatalog(downloadedPath, catalogPath, error),
		"valid downloaded catalog should be installed: " + error);
	Check(!std::filesystem::exists(downloadedPath), "installed download should be renamed away");
	umami::Catalog catalog;
	Check(catalog.Load(catalogPath, error), "installed catalog should load: " + error);
	Check(catalog.Find("replacement") != nullptr, "installed catalog should contain replacement entry");

	Check(WriteText(downloadedPath, "{\"version\":1,\"apps\":[{\"id\":\"broken\"}]}"),
		"invalid downloaded catalog fixture should be written");
	Check(!umami::InstallDownloadedCatalog(downloadedPath, catalogPath, error),
		"invalid downloaded catalog should be rejected");
	Check(catalog.Load(catalogPath, error), "previous catalog should remain after a rejected download: " + error);
	Check(catalog.Find("replacement") != nullptr, "rejected download should not replace the catalog");

	std::filesystem::remove_all(directory, status);
	Check(!status, "refresh test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestReleaseParsing() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-package-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::create_directories(directory, status);
	Check(!status, "package test directory should be created");
	std::filesystem::path releasePath = directory / "release.json";
	const std::string releaseJson = R"({
  "tag_name": "v1.2.3",
  "assets": [
    {"name":"example-1.2.3-x86_gcc2.hpkg","browser_download_url":"https://example.invalid/gcc2"},
    {"name":"example-1.2.3-x86_64.hpkg","browser_download_url":"https://example.invalid/x64"}
  ]
})";
	Check(WriteText(releasePath, releaseJson), "release fixture should be written");
	umami::CatalogEntry entry;
	entry.id = "example";
	entry.assetPattern = "^example-.*-{arch}\\.hpkg$";
	umami::ReleaseInfo release;
	std::string error;
	Check(umami::ParseReleaseFile(releasePath, entry, "x86_64", false, release, error),
		"matching release asset should be parsed: " + error);
	Check(release.tag == "v1.2.3", "release tag should be parsed");
	Check(release.asset.name == "example-1.2.3-x86_64.hpkg", "matching architecture should be selected");
	Check(!umami::ParseReleaseFile(releasePath, entry, "arm64", false, release, error),
		"missing architecture should be rejected");

	const std::string pantryReleasesJson = R"([
  {
    "tag_name": "other-v9.0",
    "draft": false,
    "prerelease": false,
    "assets": [{"name":"other-9.0-x86_64.hpkg","browser_download_url":"https://example.invalid/other"}]
  },
  {
    "tag_name": "v2.0-beta1-example",
    "draft": false,
    "prerelease": true,
    "assets": [{"name":"example-2.0-beta1-x86_64.hpkg","browser_download_url":"https://example.invalid/beta"}]
  },
  {
    "tag_name": "v1.4-example",
    "draft": false,
    "prerelease": false,
    "assets": [{"name":"example-1.4-x86_64.hpkg","browser_download_url":"https://example.invalid/stable"}]
  }
])";
	Check(WriteText(releasePath, pantryReleasesJson), "pantry release fixture should be written");
	entry.releaseTagPattern = "^v[0-9].*-example$";
	Check(umami::ParseReleaseFile(releasePath, entry, "x86_64", false, release, error),
		"matching stable pantry release should be parsed: " + error);
	Check(release.tag == "v1.4-example", "stable pantry release should match the product namespace");
	Check(umami::ParseReleaseFile(releasePath, entry, "x86_64", true, release, error),
		"matching prerelease pantry release should be parsed: " + error);
	Check(release.tag == "v2.0-beta1-example", "prerelease pantry release should match the product namespace");

	std::filesystem::remove_all(directory, status);
	Check(!status, "package test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestStateWriting() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-state-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::create_directories(directory, status);
	Check(!status, "state test directory should be created");
	std::filesystem::path statePath = directory / "installed.json";
	umami::InstalledEntry entry;
	entry.packageName = "example";
	entry.packageVersion = "1.2.3-1";
	entry.releaseTag = "v1.2.3";
	entry.asset = "example-1.2.3-1-x86_64.hpkg";
	entry.sha256 = "0123456789abcdef";
	entry.scope = "user";
	entry.installedAt = "2026-10-18T00:00:00Z";
	umami::InstalledState state;
	state.Set("example", entry);
	std::string error;
	Check(state.Save(statePath, error), "installed state should save: " + error);
	umami::InstalledState loaded;
	Check(loaded.Load(statePath, error), "saved state should reload: " + error);
	Check(loaded.Find("example") != nullptr, "saved state entry should be present");
	Check(loaded.Remove("example"), "saved state entry should be removable");
	Check(loaded.Save(statePath, error), "empty state should save: " + error);
	Check(loaded.Load(statePath, error), "empty state should reload: " + error);
	Check(loaded.Entries().empty(), "reloaded state should be empty");

	std::filesystem::remove_all(directory, status);
	Check(!status, "state test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestRecipeLoading() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-recipe-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::create_directories(directory, status);
	Check(!status, "recipe test directory should be created");
	std::filesystem::path recipePath = directory / "example.json";
	const std::string recipeJson = R"({
  "$schema": "../schema/recipe-v1.schema.json",
  "version": 1,
  "app": {
    "id": "example",
    "name": "Example",
    "description": "An example Haiku application.",
    "provider": "github",
    "repo": "sikosis/umami-pantry",
    "release_tag_pattern": "^v[0-9].*-example$",
    "asset_pattern": "^example-.*-{arch}\\.hpkg$",
    "package_name": "example",
    "channel": "stable"
  }
})";
	Check(WriteText(recipePath, recipeJson), "recipe fixture should be written");
	umami::RecipeProposal proposal;
	std::string error;
	Check(umami::LoadRecipe(recipePath, proposal, error), "valid recipe should load: " + error);
	Check(proposal.app.id == "example", "recipe id should be parsed");
	Check(proposal.app.repository == "sikosis/umami-pantry", "recipe repository should be parsed");
	Check(proposal.app.releaseTagPattern == "^v[0-9].*-example$", "recipe release tag pattern should be parsed");
	Check(proposal.contents == recipeJson, "reviewed recipe contents should be preserved exactly");

	Check(WriteText(recipePath, "{\"version\":1,\"app\":{\"id\":\"broken\"}}"),
		"invalid recipe fixture should be written");
	Check(!umami::LoadRecipe(recipePath, proposal, error), "incomplete recipe should be rejected");

	std::filesystem::remove_all(directory, status);
	Check(!status, "recipe test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

#endif

void TestPackageParsing() {
	umami::PackageDetails details;
	std::string error;
	Check(umami::ParsePackageInfo("package-attributes:\n\tname: example\n\tarchitecture: x86_64\n\tversion: 1.2.3-1\n\tvendor: Haiku Project\n",
		details, error), "package metadata should be parsed: " + error);
	Check(details.name == "example", "package name should be parsed");
	Check(details.version == "1.2.3-1", "package version should be parsed");
	Check(details.architecture == "x86_64", "package architecture should be parsed");
	Check(details.vendor == "Haiku Project", "multi-word package vendor should be parsed");
	Check(!umami::ParsePackageInfo("name: incomplete\n", details, error),
		"incomplete package metadata should be rejected");
}
//---------------------------------------------------------------------------------------------------------------------------------//

void TestRepositoryMetadataAndRemoval() {
	std::filesystem::path directory = std::filesystem::temp_directory_path()
		/ ("umami-repository-tests-" + std::to_string(static_cast<long long>(getpid())));
	std::error_code status;
	std::filesystem::remove_all(directory, status);
	std::filesystem::create_directories(directory / "packages", status);
	Check(!status, "repository package directory should be created");
	std::string error;
	const std::string baseUrl = "https://packages.example.com/umami/r1beta6/x86_64/current";
	const std::string identifier = "tag:example.com,2026:repositories/umami/r1beta6/x86_64";
	const std::string fields = "name Umami\nvendor Sikosis\nsummary Test\nidentifier " + identifier + '\n';
	const auto infoPath = directory / "repo.info";
	Check(WriteText(infoPath, fields + "baseurl " + baseUrl + "\narchitecture x86_64\n"),
		"repo.info fixture should be written");

	umami::RepositoryInfo info;
	Check(umami::LoadRepositoryInfo(infoPath, info, error), "repo.info should load: " + error);
	Check(info.name == "Umami", "repository name should be preserved");
	Check(info.baseUrl == baseUrl, "repository base URL should be preserved");
	Check(info.identifier == identifier, "repository identifier should be preserved");
	Check(info.architecture == "x86_64", "repository architecture should be preserved");
	Check(WriteText(directory / "packages" / "example-1.0-1-x86_64.hpkg", "fixture"),
		"package removal fixture should be written");
	Check(!umami::RemoveRepositoryPackage(directory, "../outside.hpkg", error),
		"package removal should reject directory traversal");
	Check(umami::RemoveRepositoryPackage(directory, "example-1.0-1-x86_64.hpkg", error),
		"package should be removable by exact filename: " + error);
	Check(!std::filesystem::exists(directory / "packages" / "example-1.0-1-x86_64.hpkg"),
		"removed package should no longer exist");

	Check(WriteText(infoPath, fields + "baseurl http://packages.example.com/umami\narchitecture x86_64\n"),
		"insecure repo.info fixture should be written");
	Check(!umami::LoadRepositoryInfo(infoPath, info, error), "insecure repository URL should be rejected");
	Check(WriteText(infoPath, fields + "baseurl " + baseUrl + "\narchitecture x86-64\n"),
		"invalid architecture fixture should be written");
	Check(!umami::LoadRepositoryInfo(infoPath, info, error),
		"repository architecture with unsupported punctuation should be rejected");
	std::filesystem::remove_all(directory, status);
	Check(!status, "repository test directory should be removable");
}
//---------------------------------------------------------------------------------------------------------------------------------//

}

int main(int argumentCount, char** arguments) {
	if (argumentCount == 2 && std::string(arguments[1]) == "--return-failure")
		return 7;
	sProgramPath = arguments[0];

	TestProcessOutput();
	TestProcessFailure();
#if 0 // Cookbook tests
	TestPaths();
	TestCatalogAndState();
	TestDownloadedCatalogInstallation();
	TestReleaseParsing();
	TestStateWriting();
	TestRecipeLoading();
#endif
	TestPackageParsing();
	TestRepositoryMetadataAndRemoval();
	if (sFailures != 0) {
		std::cerr << sFailures << " test(s) failed\n";
		return 1;
	}
	std::cout << "All tests passed\n";
	return 0;
}
//---------------------------------------------------------------------------------------------------------------------------------//
