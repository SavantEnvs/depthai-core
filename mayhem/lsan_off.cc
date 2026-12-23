// Leak detection off at build time (ASan and UBSan stay fully active); see docs/rules/c.md.
extern "C" int __lsan_is_turned_off() { return 1; }
