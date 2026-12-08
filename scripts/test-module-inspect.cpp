/*
 * Host test for the PS4 SELF/ELF module inspector.
 *
 * The console loader receives SELF files, so the diagnostic parser has to
 * find the embedded ELF header instead of reading the SELF wrapper.  This
 * test builds both forms from the host's own ELF and checks the offsets,
 * type/machine fields and PT_TLS detection without the SDK.
 */

#include "xbmc/platform/ps4/PS4ModuleFile.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

namespace
{

int g_failures = 0;

void Check(bool condition, const char* what)
{
  if (condition)
    return;
  std::fprintf(stderr, "FAIL: %s\n", what);
  ++g_failures;
}

std::vector<unsigned char> ReadFile(const std::string& path)
{
  std::ifstream in(path, std::ios::binary);
  return std::vector<unsigned char>((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
}

void WriteFile(const std::string& path, const std::vector<unsigned char>& bytes)
{
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
}

uint16_t ReadLe16(const unsigned char* data)
{
  uint16_t value{};
  std::memcpy(&value, data, sizeof(value));
  return value;
}

uint64_t ReadLe64(const unsigned char* data)
{
  uint64_t value{};
  std::memcpy(&value, data, sizeof(value));
  return value;
}

void WriteLe16(unsigned char* data, uint16_t value)
{
  std::memcpy(data, &value, sizeof(value));
}

/* Turn the first PT_LOAD of an x86-64 ELF into PT_TLS (type 7). */
bool MakeTlsElf(std::vector<unsigned char>& elf)
{
  if (elf.size() < 64 || elf[0] != 0x7f || elf[1] != 'E' || elf[2] != 'L' || elf[3] != 'F')
    return false;
  if (elf[4] != 2 || elf[5] != 1)
    return false;

  const uint64_t phoff = ReadLe64(elf.data() + 32);
  const uint16_t phentsize = ReadLe16(elf.data() + 54);
  const uint16_t phnum = ReadLe16(elf.data() + 56);
  if (phentsize < 56 || phnum == 0)
    return false;
  if (phoff > elf.size() || static_cast<uint64_t>(phnum) * phentsize > elf.size() - phoff)
    return false;

  for (uint16_t i = 0; i < phnum; ++i)
  {
    unsigned char* ph = elf.data() + phoff + static_cast<uint64_t>(i) * phentsize;
    if (ReadLe16(ph) == 1) // PT_LOAD
    {
      WriteLe16(ph, 7); // PT_TLS
      return true;
    }
  }
  return false;
}

std::vector<unsigned char> MakeSelf(const std::vector<unsigned char>& elf)
{
  std::vector<unsigned char> self(0x120, 0);
  self[0] = 0x4f;
  self[1] = 0x15;
  self[2] = 0x3d;
  self[3] = 0x1d;
  self.insert(self.end(), elf.begin(), elf.end());
  return self;
}

} // namespace

int main()
{
  char dirTemplate[] = "/tmp/ps4-module-inspect.XXXXXX";
  char* dir = mkdtemp(dirTemplate);
  if (dir == nullptr)
  {
    std::fprintf(stderr, "FAIL: mkdtemp\n");
    return 1;
  }
  const std::string base(dir);

  const std::vector<unsigned char> elf = ReadFile("/bin/true");
  Check(elf.size() > 64, "host /bin/true is an ELF");
  if (elf.size() <= 64)
    return 1;

  const std::string rawPath = base + "/raw.elf";
  WriteFile(rawPath, elf);
  const PS4ModuleFileInfo raw = PS4InspectModuleFile(rawPath.c_str());
  Check(raw.elf && !raw.self, "raw ELF is detected as ELF");
  Check(raw.elfOffset == 0, "raw ELF offset is zero");
  Check(raw.size == static_cast<int64_t>(elf.size()), "raw ELF size");
  Check(raw.phnum > 0, "raw ELF program headers");
  Check(raw.type == 2 || raw.type == 3, "raw ELF type");
  Check(raw.machine == 62, "raw ELF machine is x86-64");
  Check(!raw.tls, "raw ELF has no PT_TLS");

  const std::string selfPath = base + "/wrapped.self";
  WriteFile(selfPath, MakeSelf(elf));
  const PS4ModuleFileInfo wrapped = PS4InspectModuleFile(selfPath.c_str());
  Check(wrapped.self && wrapped.elf, "SELF is detected and its ELF parsed");
  Check(wrapped.elfOffset == 0x120, "embedded ELF offset");
  Check(wrapped.type == raw.type && wrapped.machine == raw.machine,
        "embedded ELF type and machine");
  Check(wrapped.phnum == raw.phnum, "embedded ELF program header count");
  Check(!wrapped.tls, "embedded ELF has no PT_TLS");

  std::vector<unsigned char> tlsElf = elf;
  Check(MakeTlsElf(tlsElf), "PT_TLS fixture");
  const std::string tlsPath = base + "/tls.elf";
  WriteFile(tlsPath, tlsElf);
  const PS4ModuleFileInfo tls = PS4InspectModuleFile(tlsPath.c_str());
  Check(tls.elf && tls.tls, "raw ELF PT_TLS is reported");

  const std::string tlsSelfPath = base + "/tls.self";
  WriteFile(tlsSelfPath, MakeSelf(tlsElf));
  const PS4ModuleFileInfo tlsWrapped = PS4InspectModuleFile(tlsSelfPath.c_str());
  Check(tlsWrapped.self && tlsWrapped.elf && tlsWrapped.tls, "SELF PT_TLS is reported");
  Check(tlsWrapped.elfOffset == 0x120, "SELF PT_TLS offset");

  std::vector<unsigned char> headerOnly(0x120, 0);
  headerOnly[0] = 0x4f;
  headerOnly[1] = 0x15;
  headerOnly[2] = 0x3d;
  headerOnly[3] = 0x1d;
  const std::string headerPath = base + "/header.self";
  WriteFile(headerPath, headerOnly);
  const PS4ModuleFileInfo header = PS4InspectModuleFile(headerPath.c_str());
  Check(header.self && !header.elf, "SELF without ELF is reported as such");

  const PS4ModuleFileInfo missing = PS4InspectModuleFile((base + "/missing").c_str());
  Check(missing.size == -1 && !missing.elf && !missing.self, "missing file");

  const std::string shortPath = base + "/short.bin";
  WriteFile(shortPath, std::vector<unsigned char>(32, 0));
  const PS4ModuleFileInfo shortFile = PS4InspectModuleFile(shortPath.c_str());
  Check(shortFile.size == 32 && !shortFile.elf && !shortFile.self, "truncated file");

  unlink(rawPath.c_str());
  unlink(selfPath.c_str());
  unlink(tlsPath.c_str());
  unlink(tlsSelfPath.c_str());
  unlink(headerPath.c_str());
  unlink(shortPath.c_str());
  rmdir(dir);

  if (g_failures != 0)
  {
    std::fprintf(stderr, "%d module-inspect checks failed\n", g_failures);
    return 1;
  }
  std::printf("module-inspect PASS\n");
  return 0;
}
