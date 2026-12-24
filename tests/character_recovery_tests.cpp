// Local resources are optional. No game data is stored in or fetched by this test.
// Run in a private temporary directory. Argument 1 is a read-only assets/characters
// folder from a previous installation, when available.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "character/character_packages.h"
#include "character/evil_ryu_palette.h"
#include "character/evil_ryu_sprites.h"
#include "character/secret_select.h"
#include "character/ultra_portraits.h"
#include "character/violent_ken_data.h"

namespace fs = std::filesystem;
using namespace ssf2t::character;
using namespace ssf2t::online;
#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (0)

int main(int argc, char** argv) {
  const auto root = fs::temp_directory_path() /
      ("hdre-fighters-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  REQUIRE(fs::create_directory(root));
  const auto profile = root / "user";
  const auto local = CharacterPackageFolder(profile);
  REQUIRE(!InstallCharacterBytes(profile, "../evil_ryu_palette.bin", "bad"));
  REQUIRE(!InstallCharacterBytes(profile, "unknown.bin", "bad"));
  REQUIRE(!InstallCharacterBytes(profile, kEvilRyuPaletteFile, "bad"));
  auto fresh = InspectCharacterPackages(ResolveCharacterPackages(profile, {}, root / "game"));
  REQUIRE(!fresh.evil_ryu && !fresh.violent_ken && !fs::exists(local));
  const auto old = root / "runtime" / "0123456789abcdef0123456789abcdef";
  const auto source = CharacterPackageFolder(old);
  fs::create_directories(source);
  std::ofstream(source / kUltraPortraitFile) << "bad";
  REQUIRE(!ImportCharacterArchive(profile, source / kUltraPortraitFile));
  REQUIRE(InspectCharacterPackages(ResolveCharacterPackages(profile, {})).valid == 0);
  REQUIRE(!fs::exists(local));
  fs::remove(source / kUltraPortraitFile);

  for (int mine = 0; mine < 8; ++mine) {
    for (int peer = 0; peer < 8; ++peer) {
      const SecretCapabilities first{{true,true,true},SecretSet::FromBits(mine)};
      const SecretCapabilities second{{true,true,true},SecretSet::FromBits(peer)};
      const auto roster = EffectiveSecrets(first, second);
      REQUIRE(roster.Bits() == (mine & peer));
      REQUIRE(EffectiveSecrets(second, first) == roster);
      for (uint8_t mode : {kArcadeGameMode, kLocalVersusGameMode, kTrainingGameMode, kOnlineSelectMode}) {
        SecretCellInputs choice{};
        choice.online_select = OnlineSelectMode(mode);
        choice.akuma_option = first.enabled.akuma;
        choice.ultra_option = first.enabled.evil_ryu || first.enabled.violent_ken;
        choice.evil_ryu_packages = first.enabled.evil_ryu;
        choice.violent_ken_packages = first.enabled.violent_ken;
        choice.violent_ken_gameplay = true;
        choice.negotiated = roster;
        const auto cells = ResolveSecretCells(choice);
        const auto allowed = choice.online_select ? roster : first.enabled;
        REQUIRE(cells.akuma == allowed.akuma && cells.evil_ryu == allowed.evil_ryu &&
                cells.violent_ken == allowed.violent_ken);
        choice.violent_ken_gameplay = false;
        REQUIRE(!ResolveSecretCells(choice).violent_ken);
      }
    }
  }
  std::puts("Empty profile, damaged data, 64 roster pairs x 4 modes passed");
  if (argc == 2) {
    const auto prior = fs::absolute(argv[1]);
    const auto available = InspectCharacterPackages(prior);
    REQUIRE(available.evil_ryu && available.violent_ken);
    const auto adjacent = root / "squashfs-root/usr/bin/assets/characters";
    fs::create_directories(adjacent);
    fs::copy_file(prior / kEvilRyuPaletteFile, adjacent / kEvilRyuPaletteFile);
    const auto first = root / "Data/user";
    const auto recovered = ResolveCharacterPackages(first, CharacterPackageFolder(root));
    REQUIRE(recovered == CharacterPackageFolder(first));
    REQUIRE(InspectCharacterPackages(recovered).valid == 1);
    REQUIRE(fs::is_regular_file(adjacent / kEvilRyuPaletteFile));
    fs::remove(adjacent / kEvilRyuPaletteFile);
    fs::remove(recovered / kEvilRyuPaletteFile);
    for (auto path : {recovered, adjacent}) {
      while (path != root) {
        REQUIRE(fs::remove(path));
        path = path.parent_path();
      }
    }
    fs::create_directories(local);
    std::ifstream bytes(prior / kEvilRyuPaletteFile, std::ios::binary);
    const std::string payload((std::istreambuf_iterator<char>(bytes)), {});
    REQUIRE(!payload.empty());
    REQUIRE(!InstallCharacterBytes(profile, "../evil_ryu_palette.bin", payload));
    REQUIRE(InstallCharacterBytes(profile, kEvilRyuPaletteFile, payload));
    const auto stamp = fs::last_write_time(local / kEvilRyuPaletteFile);
    std::ofstream(local / kUltraPortraitFile) << "old";
    std::ofstream(local / "keep.txt") << "keep";
    for (auto& item : kCharacterPackages) {
      if (item.need == PackageNeed::kRequired && item.owner != PackageOwner::kViolentKen)
        fs::copy_file(prior / item.file, source / item.file);
    }
    auto partial = InspectCharacterPackages(ResolveCharacterPackages(profile, {}));
    REQUIRE(partial.evil_ryu && !partial.violent_ken);
    REQUIRE(fs::file_size(local / "ultra_portraits.bin.previous") == 3);
    REQUIRE(!fs::exists(CharacterPackageFolder(root / "files")));
    REQUIRE(InspectCharacterPackages(ResolveCharacterPackages(root / "files", {})).valid == 0);
    const auto installed = ResolveCharacterPackages(profile, prior);
    REQUIRE(installed == local);
    const auto complete = ValidateCharacterPackages(installed);
    REQUIRE(complete.valid == available.valid && complete.evil_ryu && complete.violent_ken);
    std::printf("%zu validated packages recovered\n", complete.valid);
    REQUIRE(ResolveCharacterPackages(profile, {}) == local);
    REQUIRE(fs::last_write_time(local / kEvilRyuPaletteFile) == stamp);
    REQUIRE(fs::file_size(local / "keep.txt") == 4);
    std::ofstream(local / kUltraPortraitFile) << "second damage";
    REQUIRE(InspectCharacterPackages(ResolveCharacterPackages(profile, prior)).valid == available.valid);
    REQUIRE(fs::file_size(local / "ultra_portraits.bin.previous") == 3);
    size_t preserved_again = 0;
    for (const auto& entry : fs::directory_iterator(local)) {
      if (entry.path().filename().string().starts_with("ultra_portraits.bin.previous-")) {
        REQUIRE(fs::file_size(entry.path()) == 13);
        ++preserved_again;
        fs::remove(entry.path());
      }
    }
    REQUIRE(preserved_again == 1);
    SetEvilRyuPaletteDirectory(local);
    SetEvilSpriteDirectory(local);
    SetViolentKenDirectory(local);
    REQUIRE(LoadedEvilRyuPalette() && LoadedEvilRyuHdPalette());
    REQUIRE(LoadedViolentKenPalette() && LoadedViolentKenHdPalette());
    REQUIRE(ViolentKenGameplayReady());
    REQUIRE(LoadedEvilArt(EvilArt::kLargePortrait) && LoadedViolentKenArt(EvilArt::kLargePortrait));
    for (auto which : {UltraPortrait::kEvilRyu, UltraPortrait::kViolentKen}) {
      auto image = LoadUltraPortrait(local / kUltraPortraitFile, which);
      REQUIRE(!image.error && image.width == 128 && image.height == 128);
    }
    std::puts("Prior slot, partial profile, preservation, palettes, portraits and gameplay passed");
    for (auto& item : kCharacterPackages) {
      fs::remove(local / item.file);
      fs::remove(source / item.file);
    }
    fs::remove(local / "ultra_portraits.bin.previous");
    fs::remove(local / "keep.txt");
    for (const auto& path : {local, local.parent_path(), profile}) fs::remove(path);
  }
  for (const auto& path : {source, source.parent_path(), old, old.parent_path(), root}) fs::remove(path);
}
