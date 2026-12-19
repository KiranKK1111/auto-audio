// What a VST3 file holds, read from the list of classes its factory publishes: the name, the maker
// and the kind of each (an instrument, or something else). The file is loaded and asked; nothing
// of it is created. Used to offer only instruments in Auto Compose's rack (3.2.0); a bundle that
// carries a moduleinfo.json is read from that file instead and never comes here.
// Kept apart from the JUCE code: this is the plain C interface of the VST3 SDK and of Windows.
#include <cstring>
#include <string>
#include <vector>
struct AutoComposeVstClass {
  std::string name, vendor, sub, version;
  bool instrument = false;
};
bool autoComposeVstClasses(const std::wstring &module, std::vector<AutoComposeVstClass> &out);
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace {
// The interfaces of the VST3 SDK (pluginterfaces/base/ipluginbase.h) as far as they are needed.
struct Unknown {
  virtual int __stdcall queryInterface(const char *iid, void **obj) = 0;
  virtual unsigned __stdcall addRef() = 0;
  virtual unsigned __stdcall release() = 0;
};
struct FactoryInfo {
  char vendor[64], url[256], email[128];
  int flags;
};
struct ClassInfo {
  char cid[16];
  int cardinality;
  char category[32], name[64];
};
struct ClassInfo2 {
  char cid[16];
  int cardinality;
  char category[32], name[64];
  unsigned classFlags;
  char subCategories[128], vendor[64], version[64], sdkVersion[64];
};
struct Factory : Unknown {
  virtual int __stdcall getFactoryInfo(FactoryInfo *) = 0;
  virtual int __stdcall countClasses() = 0;
  virtual int __stdcall getClassInfo(int, ClassInfo *) = 0;
  virtual int __stdcall createInstance(const char *, const char *, void **) = 0;
};
struct Factory2 : Factory {
  virtual int __stdcall getClassInfo2(int, ClassInfo2 *) = 0;
};
// IPluginFactory2: 0007B650-F24B4C0B-A464EDB9-F00B2ABB, in the byte order Windows uses.
const unsigned char factory2Id[16] = {0x50, 0xB6, 0x07, 0x00, 0x4B, 0xF2, 0x0B, 0x4C, 0xA4, 0x64, 0xED, 0xB9, 0xF0, 0x0B, 0x2A, 0xBB};
struct Raw {
  char name[64], vendor[64], sub[128], category[32], version[64];
};
// Asks the factory. Plain data in, plain data out, so that a file that falls over while it is
// asked can be caught here (a structured exception) and counted as unreadable.
int ask(HMODULE module, Raw *list, int most) {
  int count = 0;
  __try {
    using Get = Factory *(__stdcall *)();
    using Init = bool(__stdcall *)();
    auto get = reinterpret_cast<Get>(GetProcAddress(module, "GetPluginFactory"));
    if (!get)
      return -1;
    if (auto init = reinterpret_cast<Init>(GetProcAddress(module, "InitDll")))
      init();
    if (Factory *factory = get()) {
      FactoryInfo maker{};
      factory->getFactoryInfo(&maker);
      void *second = nullptr;
      const bool hasSecond = factory->queryInterface(reinterpret_cast<const char *>(factory2Id), &second) == 0 && second != nullptr;
      const int classes = factory->countClasses();
      for (int i = 0; i < classes && count < most; ++i) {
        Raw &r = list[count];
        std::memset(&r, 0, sizeof(r));
        if (hasSecond) {
          ClassInfo2 info{};
          if (static_cast<Factory2 *>(second)->getClassInfo2(i, &info) != 0)
            continue;
          std::memcpy(r.name, info.name, 63);
          std::memcpy(r.vendor, info.vendor[0] ? info.vendor : maker.vendor, 63);
          std::memcpy(r.sub, info.subCategories, 127);
          std::memcpy(r.category, info.category, 31);
          std::memcpy(r.version, info.version, 63);
        } else {
          count = -1; // a factory of the first kind does not say what its classes are for
          break;
        }
        ++count;
      }
      if (hasSecond)
        static_cast<Unknown *>(second)->release();
      factory->release();
    } else
      count = -1;
    if (auto done = reinterpret_cast<Init>(GetProcAddress(module, "ExitDll")))
      done();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return -1;
  }
  return count;
}
} // namespace
bool autoComposeVstClasses(const std::wstring &module, std::vector<AutoComposeVstClass> &out) {
  out.clear();
  const UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX); // a file that misses a library opens no box
  HMODULE handle = LoadLibraryExW(module.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  SetErrorMode(mode);
  if (!handle)
    return false;
  std::vector<Raw> raw(512);
  const int count = ask(handle, raw.data(), int(raw.size()));
  FreeLibrary(handle);
  if (count < 0)
    return false;
  for (int i = 0; i < count; ++i) {
    if (std::strcmp(raw[size_t(i)].category, "Audio Module Class") != 0)
      continue;
    AutoComposeVstClass c;
    c.name = raw[size_t(i)].name;
    c.vendor = raw[size_t(i)].vendor;
    c.sub = raw[size_t(i)].sub;
    c.version = raw[size_t(i)].version;
    c.instrument = c.sub.find("Instrument") != std::string::npos;
    out.push_back(c);
  }
  return true;
}
#else
bool autoComposeVstClasses(const std::wstring &, std::vector<AutoComposeVstClass> &out) {
  out.clear();
  return false;
}
#endif
