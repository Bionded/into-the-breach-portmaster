// A constructor in the native libc++ throws, Mach-O code catches. Tests the machismo patches for exceptions; build.sh makes it.
// Built as a macOS arm64 program without Apple's SDK, so the few declarations are here.
extern "C" int puts(const char *);
extern "C" int fflush(void *);

namespace std {
class exception { public: virtual ~exception() noexcept; virtual const char *what() const noexcept; };
class runtime_error : public exception {
	void *msg;
public:
	~runtime_error() noexcept override;
	const char *what() const noexcept override;
};
inline namespace __1 {
class locale { void *impl; public: explicit locale(const char *); ~locale(); };
}
}

// A frame that Apple's compact unwind format cannot describe, so that the program gets a __eh_frame section, as the game
// has one. It stands between other code, so the two tables overlap: libgcc before GCC 13 misses all code after it unless both are registered as one.
asm(".text\n.p2align 2\n_before:\n.cfi_startproc\nret\n.cfi_endproc\n_odd_frame:\n.cfi_startproc\n"
	"sub sp, sp, #32\n.cfi_def_cfa_offset 32\nstr x30, [sp, #8]\n.cfi_offset w30, -24\n"
	"blr x0\n"
	"ldr x30, [sp, #8]\nadd sp, sp, #32\nret\n.cfi_endproc\n");
extern "C" void odd_frame(void (*)());

static int unwound;
struct Guard { ~Guard() { unwound++; } };

__attribute__((noinline)) static void make(const char *name) { Guard g; std::locale l(name); }

static void make_bad() { make("no_SUCH"); }

int main()
{
	int any = 0, typed = 0, odd = 0;
	make("C");
	try { make("no_SUCH"); } catch (...) { any = 1; }
	puts(any ? "ok catch (...)" : "FAIL catch (...)");
	try { make("no_SUCH"); }
	catch (const std::runtime_error &e) { typed = 1; puts(e.what()); }
	catch (...) { }
	puts(typed ? "ok typed catch" : "FAIL typed catch");
	try { odd_frame(make_bad); } catch (const std::runtime_error &) { odd = 1; }
	puts(odd ? "ok through __eh_frame" : "FAIL through __eh_frame");
	puts(unwound == 4 ? "ok destructors" : "FAIL destructors");
	fflush(nullptr); // machismo ends without flushing
	return any && typed && odd && unwound == 4 ? 0 : 1;
}
