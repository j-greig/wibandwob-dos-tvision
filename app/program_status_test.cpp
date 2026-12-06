// Unit tests for the OSC 7501 parser, store and scanner (program_status.cpp). ctest: program_status.
#include "program_status.h"

#include <cstdio>
#include <string>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

using namespace pstatus;

int main() {
    // base64 both ways, padding optional
    CHECK(base64Encode("Apply 3?") == "QXBwbHkgMz8=");
    std::string d;
    CHECK(base64Decode("QXBwbHkgMz8", d) && d == "Apply 3?");
    CHECK(base64Decode("QXBwbHkgMz8=", d) && d == "Apply 3?");
    CHECK(!base64Decode("QXB*", d));

    // the spec's terraform example
    Report rep;
    CHECK(parseBody("state=blocked:kind=permission:app=terraform:msg=QXBwbHkgMyB0byBhZGQsIDEgdG8gY2hhbmdlLCAwIHRvIGRlc3Ryb3k/", rep));
    CHECK(rep.rec.state == "blocked" && rep.rec.kind == "permission" && rep.rec.app == "terraform");
    CHECK(rep.rec.msg == "Apply 3 to add, 1 to change, 0 to destroy?");
    CHECK(sentence(rep.rec, "terraform") == "terraform is waiting for permission: Apply 3 to add, 1 to change, 0 to destroy?");

    // rules: no state / unknown state ignored; malformed pair skipped; kind only with blocked;
    // progress only with working/blocked; bad id ignored; control chars refused
    CHECK(!parseBody("app=x", rep));
    CHECK(!parseBody("state=sleeping", rep));
    CHECK(parseBody("state=working:junk:app=cargo:progress=40", rep) && rep.rec.app == "cargo" && rep.rec.progress == 40);
    CHECK(parseBody("state=working:kind=auth:progress=101", rep) && rep.rec.kind.empty() && rep.rec.progress == -1);
    CHECK(parseBody("state=done:progress=5", rep) && rep.rec.progress == -1);
    CHECK(!parseBody("state=idle:id=a//b", rep));
    CHECK(!parseBody("state=idle:msg=" + base64Encode("two\nlines"), rep));
    CHECK(!parseBody("state=idle:msg=" + base64Encode("c1 \xc2\x85 here"), rep));
    CHECK(parseBody(" state = idle : app = x ", rep) && rep.rec.state == "idle" && rep.rec.app == "x");
    CHECK(parseBody("state=idle:app=x:app=y", rep) && rep.rec.app == "y");
    CHECK(parseBody("?", rep) && rep.query);

    // encode -> parse round trip
    Record r; r.state = "blocked"; r.kind = "question"; r.id = "w3"; r.app = "wibwob"; r.msg = "Scramble asks: tea?"; r.progress = 7;
    std::string seq = encode(r);
    CHECK(seq.compare(0, 7, "\x1b]7501;") == 0 && seq.substr(seq.size() - 2) == "\x1b\\");
    CHECK(parseBody(seq.substr(7, seq.size() - 9), rep) && rep.rec == r);

    // store: replace whole, clear subtree, transient drop, app inheritance, headline
    Store st;
    Report a, b, c;
    parseBody("state=working:app=deploy", a);
    parseBody("state=working:id=us-east:progress=40", b);
    parseBody("state=blocked:kind=permission:id=us-east/db:msg=" + base64Encode("Approve?"), c);
    CHECK(st.apply(a.rec) && st.apply(b.rec) && st.apply(c.rec));
    CHECK(!st.apply(a.rec));   // same report: no change
    CHECK(st.effectiveApp("us-east/db") == "deploy");
    CHECK(st.headline() && st.headline()->id == "us-east/db");
    Report clr; parseBody("state=clear:id=us-east", clr);
    CHECK(st.apply(clr.rec) && st.records().size() == 1);
    Report done; parseBody("state=done:id=x", done);
    st.apply(done.rec);
    CHECK(st.dropTransient() && st.records().size() == 1 && st.records().begin()->first == "x");
    Report all; parseBody("state=clear", all);
    CHECK(st.apply(all.rec) && st.empty());

    // scanner: chunked across every byte, BEL and ST, OSC 133;A, other OSCs ignored, overflow dropped
    Scanner sc;
    std::vector<std::string> bodies;
    int prompts = 0, resets = 0;
    sc.on7501 = [&](const std::string& s) { bodies.push_back(s); };
    sc.onPrompt = [&] { ++prompts; };
    sc.onReset = [&] { ++resets; };
    std::string stream = "hi \x1b]0;title\x07 \x1b]7501;state=working:app=a\x1b\\ text \x1b]133;A\x07"
                         "\x1b]7501;state=done\x07\x1b" "c";
    for (char ch : stream) sc.feed(&ch, 1);
    CHECK(bodies.size() == 2 && bodies[0] == "state=working:app=a" && bodies[1] == "state=done");
    CHECK(prompts == 1 && resets == 1);
    std::string big = "\x1b]7501;state=idle:msg=" + std::string(5000, 'A') + "\x07\x1b]7501;state=idle\x07";
    bodies.clear();
    sc.feed(big.data(), big.size());
    CHECK(bodies.size() == 1 && bodies[0] == "state=idle");

    if (fails) { std::printf("%d failed\n", fails); return 1; }
    std::printf("program_status: all passed\n");
    return 0;
}
