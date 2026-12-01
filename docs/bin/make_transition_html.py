#!/usr/bin/env python3
"""Make the DataReel 6.4 C++ transition guide (docs/cpp_transition).

    python3 docs/bin/make_transition_html.py [RUN_LOG_DIR]

Reads every modern example in examples_modern/ and the legacy programs
its header names ("Legacy Program:"), and writes:

  docs/cpp_transition/index.html      the guide: legacy calls to C++11,
                                      C++17 and C++20, by topic
  docs/cpp_transition/examples.html   every example, with its standard
  docs/cpp_transition/examples/*.html one page per example: the legacy
                                      and modern sources side by side

RUN_LOG_DIR (optional) is the run folder of run_modern_tests.sh
(build-modern/run): each page then shows the program's output from
that run. Run this script again after an example changes.
Written 11/30/2026.
"""
import html
import os
import re
import sys

TOP = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
MODERN = os.path.join(TOP, "examples_modern")
OUT = os.path.join(TOP, "docs", "cpp_transition")
DATE = "11/30/2026"
CATS = [("threads", "Thread Examples", "examples_threads"),
        ("general", "General Examples", "examples_general"),
        ("database", "Database Examples", "examples_database"),
        ("socket", "Socket Examples", "examples_socket")]

# ---------------------------------------------------------------------
# Legacy call -> modern C++. (topic, regex found in legacy code, legacy
# name shown, modern replacement, standard, note)
# ---------------------------------------------------------------------
MAP = [
  # Threads
  ("Threads", r"\bclass\s+\w+\s*:\s*public\s+gxThread\b|CreateThread\s*\(", "gxThread subclass, CreateThread()", "std::thread t(callable, args...)", "C++11", "Any function, lambda or functor runs in the thread; arguments are copied with their types (no void *)."),
  ("Threads", r"JoinThread\s*\(", "JoinThread()", "t.join(); std::future::get()", "C++11", "join() waits; a std::async future's get() also returns the result."),
  ("Threads", r"DestroyThread\s*\(|delete\s+thread", "DestroyThread(), delete gxThread_t", "nothing: the std::thread object owns the thread", "C++11", "Join or detach before the object is destroyed, or use std::jthread, which joins itself."),
  ("Threads", r"CancelThread\s*\(|ThreadCleanupHandler", "CancelThread(), ThreadCleanupHandler()", "std::jthread::request_stop() + std::stop_token; cleanup in a destructor", "C++20", "Cancellation is cooperative: the thread checks stop_requested() or waits on a condition_variable_any with the token."),
  ("Threads", r"ExitThread\s*\(|GetThreadExitCode", "ExitThread(), GetThreadExitCode()", "return a value; std::async / std::future::get()", "C++11", "An exception thrown in the thread comes out of get()."),
  ("Threads", r"SuspendThread\s*\(|ResumeThread\s*\(", "SuspendThread(), ResumeThread()", "std::binary_semaphore acquire()/release()", "C++20", "A thread waits for itself; no thread is stopped from outside (C++11: mutex + condition_variable + bool)."),
  ("Threads", r"\b[smun]Sleep\s*\(", "sSleep(), mSleep(), uSleep(), nSleep()", "std::this_thread::sleep_for(1s), (500ms), (100us), (100ns)", "C++11 (literals C++14)", "The unit is part of the std::chrono duration type."),
  ("Threads", r"gxTHREAD_TYPE_DETACHED", "gxTHREAD_TYPE_DETACHED", "t.detach(); std::latch to wait for the work", "C++11 / C++20", "A latch replaces 'sleep and hope the threads are done'."),
  ("Threads", r"SetThreadPriority|ThreadPriorityMessage", "SetThreadPriority()", "t.native_handle() + pthread_setschedparam() / SetThreadPriority()", "platform", "The standard has no priorities; a std::priority_queue orders work."),
  ("Threads", r"gxStackSizeType|GetStackSize", "CreateThread(..., stack size)", "pthread_attr_setstacksize() / _beginthreadex()", "platform", "std::thread cannot set a stack size."),
  ("Threads", r"\bthrPool\b|CreateThreadPool", "thrPool, CreateThreadPool()", "a small pool: std::thread workers, std::queue, std::condition_variable, std::packaged_task", "C++11 (C++17 invoke_result)", "submit() returns a std::future; the destructor joins the workers."),
  ("Threads", r"\bgxMutex\b|MutexLock\s*\(", "gxMutex, MutexLock()/MutexUnlock()", "std::mutex + std::scoped_lock / std::lock_guard / std::unique_lock", "C++11 / C++17", "The lock is released by a destructor on every path, so a return cannot leave it locked."),
  ("Threads", r"MakeConsistent|gxMUTEX_OWNERDEAD_ERROR|pthread_mutex_consistent", "robust mutex, MakeConsistent()", "std::timed_mutex::try_lock_for(); a POSIX robust mutex wrapped as a Lockable", "C++11 / POSIX", "Within one process RAII locks make an abandoned mutex impossible."),
  ("Threads", r"\bgxCondition\b|ConditionWait\s*\(", "gxCondition, ConditionWait()/ConditionSignal()", "std::condition_variable wait(lock, predicate) / notify_one()", "C++11", "The predicate form handles spurious wake ups."),
  ("Threads", r"ConditionTimedWait", "ConditionTimedWait()", "std::condition_variable::wait_for() / wait_until()", "C++11", "Waits use std::chrono::steady_clock."),
  ("Threads", r"gxThreadKey|ThreadSetSpecific|ThreadGetSpecific", "gxThreadKey, ThreadSetSpecific()/ThreadGetSpecific()", "thread_local variables", "C++11", "One copy per thread, built in the thread and destroyed when it ends."),
  ("Threads", r"\bgxSemaphore\b", "gxSemaphore", "std::counting_semaphore / std::binary_semaphore", "C++20", ""),
  ("Threads", r"GetObjectID|SetClassID|ThreadStateMessage", "gxThread_t IDs and state messages", "std::thread::id, std::this_thread::get_id(); program-owned std::atomic state", "C++11", ""),
  # Strings and text
  ("Strings and text", r"\bgxString\b|\bUString\b", "gxString / UString", "std::string, std::string_view", "C++98 / C++17", "string_view looks at text without copying it."),
  ("Strings and text", r"\.(I?Find|FindLast)\s*\(", "Find(), IFind(), FindLast()", "find(), a std::search with a case-folding predicate, rfind()", "C++98", "Watch out: rfind(\"\") returns size(), where FindLast(\"\") returns -1."),
  ("Strings and text", r"\.(DeleteAt|InsertAt|ReplaceAt|ReplaceString|ReplaceChar)\s*\(", "DeleteAt(), InsertAt(), ReplaceAt(), ReplaceString()", "erase(), insert(), replace(); std::replace for characters", "C++98", "A count past the end is clamped; a position past the end throws std::out_of_range."),
  ("Strings and text", r"\.(Left|Mid|Right)\s*\(", "Left(), Mid(), Right()", "substr() on std::string or std::string_view", "C++98 / C++17", ""),
  ("Strings and text", r"TrimLeading|TrimTrailing", "TrimLeading(), TrimTrailing()", "find_first_not_of() / find_last_not_of() + substr()", "C++98", ""),
  ("Strings and text", r"ToUpper|ToLower", "ToUpper(), ToLower()", "std::transform with std::toupper on unsigned char", "C++98", ""),
  ("Strings and text", r"StringICompare|StringCompare", "StringICompare()", "a small iequals() (std::equal with a folding predicate)", "C++98", ""),
  ("Strings and text", r"\.Ato[ilf]\s*\(|\batoi\s*\(|\batol\s*\(", "Atoi(), Atol(), Atof(), atoi()", "std::from_chars() into std::optional<T>; std::stoi()", "C++17", "Overflow and junk are reported, not turned into 0."),
  ("Strings and text", r"SetWidth|SetFill|Precision\s*\(|sprintf\s*\(", "SetWidth(), SetFill(), Precision(), sprintf()", "std::format(\"{:*>10} {:.3f}\", ...)", "C++20", "C++17 and older: <iomanip> setw, setfill, setprecision."),
  ("Strings and text", r"UStringw|wchar_t", "UStringw, wide strings", "std::wstring; std::u8string (char8_t) for UTF-8", "C++98 / C++20", "std::codecvt is deprecated since C++17: convert with the platform API."),
  ("Strings and text", r"gxsBase64", "gxsBase64Encode()/Decode()", "a short RFC 4648 function over std::string_view returning std::optional", "C++17", "No standard Base64."),
  # Containers and memory
  ("Containers and memory", r"\bgxList\b|gxListNode", "gxList, gxListNode", "std::list; splice() for MoveBefore()/MoveAfter()", "C++98", "The list owns its nodes: no DestroyList()/DestroyArrayList()."),
  ("Containers and memory", r"\bgxBStree\b", "gxBStree", "std::set / std::map; extract() for ExtractFirst()", "C++98 / C++17", "A balanced tree; contains() in C++20."),
  ("Containers and memory", r"\bMemoryBuffer\b", "MemoryBuffer", "std::vector<unsigned char> or std::vector<std::byte>; std::span for views", "C++98 / C++17 / C++20", "std::search finds a byte pattern; std::fill for MemSet()."),
  ("Containers and memory", r"\bnew\s+\w+(\s*\[|\s*;|\s*\()", "new / delete", "automatic objects, containers, std::unique_ptr / std::make_unique", "C++11 / C++14", "Ownership is in the type, and release() shows a hand-over."),
  ("Containers and memory", r"strcpy|strncpy|memmove|memset", "strcpy(), strncpy(), memmove() into char arrays", "std::string; std::array<char, N> + string_view::copy()", "C++11 / C++17", ""),
  # Files and time
  ("Files and time", r"\bDiskFileB\b|df_Open|df_Create", "DiskFileB", "std::fstream (read, write, seekg/seekp, tellg)", "C++98", ""),
  ("Files and time", r"futils_|df_mkdir|df_rmdir|df_Exists|df_FileSize|df_copy|df_rename|df_remove", "futils_*(), df_mkdir(), df_copy() ...", "std::filesystem (directory_iterator, create_directory, file_size, copy_file, rename, remove, current_path)", "C++17", "Errors through std::error_code or std::filesystem_error."),
  ("Files and time", r"\bLogFile\b", "LogFile", "std::ofstream + std::chrono::system_clock + std::format", "C++11 / C++20", "Keep LogFile's 6.3 rules: owner-only file, no write through a symbolic link."),
  ("Files and time", r"\bgxConfig\b", "gxConfig", "std::getline() into a std::map; std::optional lookups; std::from_chars", "C++17", "A rewrite through a temporary file and rename()."),
  ("Files and time", r"gxDeviceCache|gxDeviceBucketCache", "gxDeviceCache, gxDeviceBucketCache", "streams buffer themselves: std::filesystem::copy_file(), out << in.rdbuf()", "C++17", ""),
  ("Files and time", r"\bclock\s*\(|CLOCKS_PER_SEC|GetSystemTime|SysTime", "clock(), SysTime, GetSystemTime()", "std::chrono::steady_clock (elapsed), system_clock (calendar)", "C++11", "clock() is CPU time, not elapsed time."),
  ("Files and time", r"\bCDate\b", "CDate", "std::chrono::year_month_day, sys_days", "C++20", "An impossible date is !ok()."),
  # Database
  ("Database (stays DataReel)", r"\bgxDatabase\b", "gxDatabase", "keep gxDatabase: a stack object, errors as exceptions, static_assert(std::is_trivially_copyable_v<Record>)", "C++17", "The standard library has no database file; the file format is DataReel's."),
  ("Database (stays DataReel)", r"\bgxBtree\b|DatabaseKeyB", "gxBtree, DatabaseKeyB key classes", "keep gxBtree; key classes with std::array storage and correct copies (rule of three); std::set for in-memory indexes", "C++11 / C++17", "DatabaseKeyB's copy keeps the other object's db_key pointer: define the copies."),
  ("Database (stays DataReel)", r"BtreeCache", "BtreeCache", "keep BtreeCache; flush it with an RAII guard", "C++11", ""),
  ("Database (stays DataReel)", r"\bPOD\b|InfoHog", "POD, InfoHog", "keep them; std::unique_ptr + release() for PODIndexFile ownership; std::optional members", "C++17", ""),
  ("Database (stays DataReel)", r"gxdJournal", "gxdJournal Begin()/Commit()/Rollback()", "keep gxdJournal; an RAII Transaction that rolls back unless commit() was called", "C++11", ""),
  ("Database (stays DataReel)", r"gxv7|dr7features", "gxv7VectorIndex, gxv7ObjRepl, gxv7ObjectClient", "keep them; std::span, <random>, std::ranges for checks", "C++20", "Needs DATAREEL7_FEATURES_DIR."),
  # Networking
  ("Networking (stays DataReel or POSIX)", r"\bgxSocket\b", "gxSocket", "keep gxSocket (C++ has no sockets); servers in std::jthread with std::stop_token and select() timeouts", "C++20", "Stopping is a request, not a canceled thread blocked in accept()."),
  ("Networking (stays DataReel or POSIX)", r"GetHostInformation|gethostbyname", "GetHostInformation(), gethostbyname()", "getaddrinfo() owned by std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>", "C++11 + POSIX/Winsock 2", "IPv4 and IPv6, thread safe."),
  ("Networking (stays DataReel or POSIX)", r"\bgxsPing\b|SOCK_RAW", "gxsPing (raw socket, root)", "unprivileged ICMP socket (SOCK_DGRAM, IPPROTO_ICMP) on Linux", "POSIX", ""),
  ("Networking (stays DataReel or POSIX)", r"\bgxSSL\b|gxsHTTPSClient", "gxSSL", "keep gxSSL; certificate checking on (SetCAList + RequireVerifyCert); RAII close", "C++11", ""),
  ("Networking (stays DataReel or POSIX)", r"gxsHTTPClient|gxsSMTPClient|gxsPOP3Client|gxsIMAPClient|gxsFTPClient|gxsTelnetClient", "gxsHTTPClient, gxsSMTPClient, gxsPOP3Client, gxsIMAPClient, gxsFTPClient, gxsTelnetClient", "keep them; std::string buffers; reply parsing with std::string_view and std::from_chars", "C++17", ""),
  ("Networking (stays DataReel or POSIX)", r"\bgxStream\b|\bgxDatagram\b|ReadRemoteBlock|WriteBlock", "gxStream, gxDatagram blocks", "keep gxStream for mutual TLS; length-checked blocks with std::span, std::endian, std::optional", "C++20", ""),
]

KW = set("""alignas alignof auto bool break case catch char char8_t class const constexpr consteval
const_cast continue co_await co_return decltype default delete do double dynamic_cast else enum explicit
export extern false float for friend goto if inline int long mutable namespace new noexcept nullptr operator
private protected public register reinterpret_cast return short signed sizeof static static_assert
static_cast struct switch template this thread_local throw true try typedef typeid typename union
unsigned using virtual void volatile while override final""".split())

TOKEN = re.compile(r'(?P<cm>//[^\n]*|/\*.*?\*/)|(?P<pp>^[ \t]*#[^\n]*)|(?P<st>"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')|(?P<id>\b[A-Za-z_]\w*\b)', re.S | re.M)


def highlight(src):
    out, pos = [], 0
    for m in TOKEN.finditer(src):
        out.append(html.escape(src[pos:m.start()]))
        t = m.group(0)
        if m.group("cm"):
            out.append('<span class="cm">%s</span>' % html.escape(t))
        elif m.group("pp"):
            out.append('<span class="pp">%s</span>' % html.escape(t))
        elif m.group("st"):
            out.append('<span class="st">%s</span>' % html.escape(t))
        elif t in KW:
            out.append('<span class="kw">%s</span>' % t)
        elif t.startswith("std"):
            out.append('<span class="sd">%s</span>' % t)
        else:
            out.append(html.escape(t))
        pos = m.end()
    out.append(html.escape(src[pos:]))
    return "".join(out)


def read(p):
    with open(p, encoding="utf-8", errors="replace") as f:
        return f.read().replace("\r\n", "\n")


def header_field(src, name):
    m = re.search(r"^// %s: (.*)$" % re.escape(name), src, re.M)
    return m.group(1).strip() if m else ""


def description(src):
    """The text after the license in the first comment block."""
    m = re.search(r"/\*(.*?)\*/", src, re.S)
    if not m:
        return ""
    text = m.group(1)
    i = text.find("<https://www.gnu.org/licenses/>.")
    if i >= 0:
        text = text[i + len("<https://www.gnu.org/licenses/>."):]
    return text.strip()


def body_only(src):
    """The code after the file header, for the side-by-side view."""
    m = re.search(r"\*/\s*\n(// -{20,} //\s*\n)?", src)
    return src[m.end():].strip("\n") + "\n" if m else src


def desc_html(text):
    out, para, items = [], [], []

    def flush():
        if para:
            out.append("<p>%s</p>" % html.escape(" ".join(para)))
            para.clear()
        if items:
            out.append("<ul>%s</ul>" % "".join("<li>%s</li>" % html.escape(i) for i in items))
            items.clear()

    for line in text.split("\n"):
        s = line.strip()
        if not s:
            flush()
        elif re.match(r"^(- |\d\. )", s):
            if para:
                out.append("<p>%s</p>" % html.escape(" ".join(para)))
                para.clear()
            items.append(re.sub(r"^(- |\d\. )", "", s))
        elif items and line.startswith("  "):
            items[-1] += " " + s
        elif re.match(r"^\s{2,}\S", line) and not para and not items:
            out.append("<pre class=\"dr-desc\">%s</pre>" % html.escape(line.rstrip()))
        else:
            para.append(s)
    flush()
    # Merge consecutive one-line pre blocks
    return re.sub(r"</pre>\s*<pre class=\"dr-desc\">", "\n", "\n".join(out))


def page(title, rel, body, active="guide"):
    nav = [("index.html", "Transition Guide", "guide"), ("examples.html", "Examples", "examples")]
    navhtml = "".join('<a href="%s%s"%s>%s</a>' % (rel, h, ' aria-current="page"' if k == active else "", t) for h, t, k in nav)
    return """<!doctype html>
<!-- ******************************* -->
<!-- ******** Start of Page ******** -->
<!-- ******************************* -->
<!-- HTML Page -->
<!-- Published By: DataReel Software Development -->
<!-- Content Last Modified: %(date)s -->
<!-- File Creation Date: %(date)s -->
<!-- Copyright (c) 1999-2026 DataReel Software Development -->
<!-- Generated by docs/bin/make_transition_html.py: edit the examples or the script, not this page. -->
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="generator" content="datareel-docs-modern">
<title>%(title)s</title>
<link rel="stylesheet" href="%(up)scss/datareel.css">
<link rel="stylesheet" href="%(rel)stransition.css">
<link rel="icon" href="%(up)simages/favicon.ico" sizes="any">
<script src="%(up)sjs/datareel.js"></script>
</head>
<body class="dr-doc dr-ct">
<header class="dr-header">
  <a class="dr-brand" href="%(up)sindex.html"><img class="dr-logo-light" src="%(up)simages/datareel_logo.svg" alt="DataReel" width="173" height="48"><img class="dr-logo-dark" src="%(up)simages/datareel_logo_dark.svg" alt="DataReel" width="173" height="48"><span>C++ Transition Guide</span></a>
  <nav class="dr-nav" aria-label="Documentation sections"><a href="%(up)sindex.html">Readme</a><a href="%(up)sexamples/examples.htm">Legacy Examples</a>%(nav)s</nav>
</header>
<main class="dr-main">
%(body)s
</main>
<footer class="dr-footer">DataReel 6.4.3 &middot; C++ transition guide &middot; Copyright (c) 2001-2026 DataReel Software Development &middot; Generated %(date)s</footer>
</body>
</html>
""" % {"title": html.escape(title), "rel": rel, "up": rel + "../", "body": body, "nav": navhtml, "date": DATE}


def collect():
    examples = []
    for cat, label, legacy_dir in CATS:
        base = os.path.join(MODERN, cat)
        for d in sorted(os.listdir(base)):
            full = os.path.join(base, d)
            if d == "common" or not os.path.isdir(full):
                continue
            srcs = sorted(f for f in os.listdir(full) if f.endswith(".cpp"))
            for f in srcs:
                p = os.path.join(full, f)
                src = read(p)
                stem = os.path.splitext(f)[0]
                name = "%s_%s" % (cat, d) + ("" if stem == "modern" else "_" + stem)
                legacy = header_field(src, "Legacy Program").split()
                includes = re.findall(r'#include "\.\./common/([\w.]+)"', src)
                examples.append({
                    "cat": cat, "dir": d, "name": name, "file": os.path.relpath(p, TOP),
                    "src": src, "std": header_field(src, "C++ Standard").split()[0],
                    "libs": header_field(src, "Libraries"), "plat": header_field(src, "Platforms"),
                    "legacy": legacy, "desc": description(src), "includes": includes,
                })
    return examples


def legacy_files(ex):
    files = list(ex["legacy"])
    dirs = sorted(set(os.path.dirname(f) for f in files))
    for d in dirs:  # The legacy program's own headers
        for h in sorted(os.listdir(os.path.join(TOP, d))):
            if h.endswith(".h") and os.path.join(d, h) not in files:
                files.append(os.path.join(d, h))
    return files


def calls_table(legacy_src, rel):
    rows = []
    for topic, rx, old, new, std, note in MAP:
        if re.search(rx, legacy_src, re.M):
            rows.append("<tr><td>%s</td><td><code>%s</code></td><td>%s</td><td>%s</td></tr>" % (
                html.escape(old), html.escape(new), html.escape(std), html.escape(note)))
    if not rows:
        return ""
    return ('<h2 id="calls">Legacy calls in this program</h2>\n<div class="dr-tablewrap"><table class="dr-table">'
            "<tr><th>Legacy</th><th>Modern C++</th><th>Standard</th><th>Notes</th></tr>%s</table></div>\n"
            '<p class="ct-small">From the <a href="%sindex.html#map">transition tables</a>.</p>' % ("".join(rows), rel))


def code_block(path, src, open_=True):
    lines = src.count("\n")
    return ('<details class="ct-file"%s><summary><code>%s</code> <span class="ct-lines">%d lines</span></summary>'
            '<pre class="dr-code ct-code">%s</pre></details>' % (" open" if open_ else "", html.escape(path), lines, highlight(src)))


def example_page(ex, logdir, prev, nxt):
    rel = "../"
    legacy_srcs = [(f, read(os.path.join(TOP, f))) for f in legacy_files(ex)]
    all_legacy = "\n".join(s for _, s in legacy_srcs)
    left = "".join(code_block(f, body_only(s)) for f, s in legacy_srcs)
    right = code_block(ex["file"], body_only(ex["src"]))
    for inc in ex["includes"]:
        p = os.path.join("examples_modern", ex["cat"], "common", inc)
        right += code_block(p, body_only(read(os.path.join(TOP, p))), open_=False)
    out = ""
    if logdir:
        lp = os.path.join(logdir, ex["name"] + ".log")
        if os.path.exists(lp):
            text = read(lp).replace(os.path.dirname(os.path.abspath(logdir)), "build-modern")
            if len(text) > 6000:
                text = text[:6000] + "\n... (cut)\n"
            out = ('<h2 id="output">Output of the modern program</h2>\n<p class="ct-small">From '
                   '<code>run_modern_tests.sh</code> on RHEL 10, GCC 14, C++20.</p>\n'
                   '<pre class="dr-code">%s</pre>\n' % html.escape(text))
    build = ("cmake -S examples_modern -B build-modern -DCMAKE_CXX_STANDARD=%s\n"
             "cmake --build build-modern --target %s\n./build-modern/%s" % (ex["std"].replace("C++", ""), ex["name"], ex["name"]))
    if "7.x" in ex["libs"]:
        build = build.replace("-DCMAKE_CXX_STANDARD", "-DDATAREEL7_FEATURES_DIR=/path/to/datareel-7.4 -DCMAKE_CXX_STANDARD")
    if "standard library only" in ex["libs"]:
        build += "\n# or without CMake:\ng++ -std=c++%s -pthread -o %s %s" % (ex["std"].replace("C++", "").lower(), ex["name"], ex["file"])
    navl = '<a href="%s.html">&larr; %s</a>' % (prev["name"], prev["name"]) if prev else "<span></span>"
    navr = '<a href="%s.html">%s &rarr;</a>' % (nxt["name"], nxt["name"]) if nxt else "<span></span>"
    body = """<p class="ct-crumbs"><a href="../examples.html">Examples</a> &rsaquo; %(cat)s</p>
<h1>%(name)s</h1>
<div class="ct-badges"><span class="ct-badge ct-std">%(std)s or later</span><span class="ct-badge">%(libs)s</span><span class="ct-badge">%(plat)s</span></div>
<p class="ct-small">Legacy: %(legacy)s &middot; Modern: <code>%(file)s</code></p>
<div class="ct-desc">%(desc)s</div>
%(calls)s
<h2 id="source">Side by side</h2>
<div class="ct-grid">
<section><h3>DataReel 6.4 (legacy)</h3>%(left)s</section>
<section><h3>Modern C++ (%(std)s)</h3>%(right)s</section>
</div>
<h2 id="build">Build and run</h2>
<pre class="dr-code">%(build)s</pre>
%(out)s
<nav class="ct-pager">%(navl)s%(navr)s</nav>
""" % {"cat": html.escape(dict((c, l) for c, l, _ in CATS)[ex["cat"]]), "name": ex["name"], "std": ex["std"],
       "libs": html.escape(ex["libs"]), "plat": html.escape(ex["plat"]),
       "legacy": ", ".join("<code>%s</code>" % html.escape(f) for f in ex["legacy"]),
       "file": html.escape(ex["file"]), "desc": desc_html(ex["desc"]), "calls": calls_table(all_legacy, rel),
       "left": left, "right": right, "build": html.escape(build), "out": out, "navl": navl, "navr": navr}
    return page(ex["name"] + " - C++ transition", rel, body, "examples")


def examples_index(examples):
    parts = ["<h1>Modern Examples</h1>",
             "<p>Every example program of DataReel 6.4 has a modern C++ equivalent in <code>examples_modern</code>. "
             "Client and server pairs are one modern program that runs both ends, so %d legacy source files map to "
             "%d modern programs. Each page shows the legacy and modern sources side by side.</p>" % (
                 sum(len(e["legacy"]) for e in examples), len(examples))]
    stds = {}
    for e in examples:
        stds[e["std"]] = stds.get(e["std"], 0) + 1
    parts.append("<p>Oldest standard needed: %s.</p>" % ", ".join(
        "%s: %d programs" % (s, stds[s]) for s in sorted(stds, key=lambda x: int(x[3:]))))
    for cat, label, _ in CATS:
        rows = []
        for e in [e for e in examples if e["cat"] == cat]:
            first = re.split(r"(?<=\.)\s", " ".join(e["desc"].split()), 1)[0]
            rows.append('<tr><td><a href="examples/%s.html"><b>%s</b></a></td><td>%s</td><td>%s</td><td>%s</td><td>%s</td></tr>' % (
                e["name"], e["name"], "<br>".join(html.escape(os.path.basename(f)) for f in e["legacy"]),
                e["std"], html.escape(e["libs"].replace(" built with the 7.x features (DATAREEL7_FEATURES_DIR)", " + 7.x features")),
                html.escape(first)))
        parts.append('<h2 id="%s">%s</h2><div class="dr-tablewrap"><table class="dr-table">'
                     "<tr><th>Program</th><th>Legacy files</th><th>Standard</th><th>Libraries</th><th>What it shows</th></tr>%s</table></div>"
                     % (cat, label, "".join(rows)))
    return page("Modern Examples - C++ transition", "", "\n".join(parts), "examples")


def guide(examples):
    topics = []
    for t in [m[0] for m in MAP]:
        if t not in topics:
            topics.append(t)
    tables = []
    for t in topics:
        rows = "".join("<tr><td>%s</td><td><code>%s</code></td><td>%s</td><td>%s</td></tr>" % (
            html.escape(old), html.escape(new), html.escape(std), html.escape(note))
            for tt, _, old, new, std, note in MAP if tt == t)
        tid = re.sub(r"[^a-z]+", "_", t.lower()).strip("_")
        tables.append('<h3 id="%s">%s</h3><div class="dr-tablewrap"><table class="dr-table"><tr><th>DataReel 6.4</th>'
                      "<th>Modern C++</th><th>Standard</th><th>Notes</th></tr>%s</table></div>" % (tid, html.escape(t), rows))
    toc = "".join('<a href="#%s">%s</a><br>' % (re.sub(r"[^a-z]+", "_", t.lower()).strip("_"), html.escape(t)) for t in topics)
    body = GUIDE_TEXT % {"n": len(examples), "nl": sum(len(e["legacy"]) for e in examples),
                         "tables": "\n".join(tables), "toc": toc}
    return page("C++ Transition Guide", "", body, "guide")


GUIDE_TEXT = """<h1>DataReel 6.4 C++ Transition Guide</h1>
<p class="ct-lead">How to move DataReel 6.x programs from the library's own classes to the C++11, C++17 and C++20 standard library, with every 6.4 example program side by side with its modern equivalent.</p>

<div class="ct-note"><b>Release status.</b> DataReel 6.4.3 is the legacy release: bug fixes and security updates only, no new features. DataReel 7.5 is the main, fully supported release. This guide changes no 6.x library feature: it is documentation and example programs. Use it to modernize the code around DataReel in an existing 6.x program, or as a first step toward DataReel 7.</div>

<div class="dr-toc-title">Contents</div>
<p class="dr-toc"><a href="#what">What moves and what stays</a><br>
<a href="#standards">C++11, C++17 and C++20 at a glance</a><br>
<a href="#map">Transition tables</a><br>%(toc)s
<a href="#gotchas">Differences that bite</a><br>
<a href="#build">Building and testing the examples</a><br>
<a href="examples.html">All %(n)d modern examples</a></p>

<h2 id="what">What moves and what stays</h2>
<p>Much of DataReel 6 was written before C++ had threads, file system calls, string views or smart pointers, so the library carried its own. Those parts now have standard replacements, and moving to them makes a program shorter, safer and portable without DataReel:</p>
<ul>
<li><b>Threads and synchronization</b> (gxThread, gxMutex, gxCondition, gxSemaphore, thread-specific data, thread pools) move to <code>&lt;thread&gt;</code>, <code>&lt;mutex&gt;</code>, <code>&lt;condition_variable&gt;</code>, <code>&lt;future&gt;</code>, <code>thread_local</code>, and in C++20 <code>std::jthread</code>, <code>std::stop_token</code>, <code>&lt;semaphore&gt;</code> and <code>&lt;latch&gt;</code>.</li>
<li><b>Strings, containers and buffers</b> (gxString, gxList, gxBStree, MemoryBuffer) move to <code>std::string</code>, <code>std::string_view</code>, <code>std::list</code>, <code>std::set</code>/<code>std::map</code>, <code>std::vector</code> and <code>std::span</code>.</li>
<li><b>Files, directories, configuration, logs and time</b> (DiskFileB, futils, gxConfig, LogFile, SysTime, CDate) move to <code>&lt;fstream&gt;</code>, <code>&lt;filesystem&gt;</code>, <code>&lt;charconv&gt;</code>, <code>&lt;chrono&gt;</code> and <code>&lt;format&gt;</code>.</li>
</ul>
<p>Other parts have <b>no standard replacement</b>, and stay DataReel classes, with modern C++ around them:</p>
<ul>
<li><b>The object database</b> (gxDatabase, gxBtree, POD, InfoHog, the page cache and journal): the file format is DataReel's, and DataReel 7 reads and writes the same files. The examples keep the classes and add RAII, exceptions, compile-time layout checks and std::filesystem.</li>
<li><b>Sockets, TLS and the protocol clients</b> (gxSocket, gxSSL, gxStream, HTTP, SMTP, POP3, IMAP, FTP, telnet): C++20 and C++23 did not adopt networking. The examples keep the classes, run servers in <code>std::jthread</code>s that stop through a <code>std::stop_token</code>, and parse replies with <code>std::string_view</code> and <code>std::from_chars</code>.</li>
<li><b>HTML and XML parsing</b>: no standard parser. The examples show what the standard library gives (fast scanning with string_view) and point to parser libraries.</li>
</ul>
<p>The %(n)d modern programs cover all %(nl)d source files of the 6.4 example programs. Every one of them builds with each C++ standard from the one it names up to C++20 and runs as a self test: client and server pairs run both ends in one process on 127.0.0.1, and the protocol clients talk to a scripted local server, so no network or outside server is needed.</p>

<h2 id="standards">C++11, C++17 and C++20 at a glance</h2>
<div class="dr-tablewrap"><table class="dr-table">
<tr><th>Standard</th><th>What it brings to a DataReel 6 program</th></tr>
<tr><td><b>C++11</b></td><td><code>std::thread</code>, <code>std::mutex</code>, <code>std::condition_variable</code>, <code>std::async</code>/<code>std::future</code>, <code>thread_local</code>, <code>std::chrono</code>, <code>std::unique_ptr</code>, lambdas, <code>auto</code>, range-for, move semantics, <code>std::array</code>, <code>std::unordered_map</code>, <code>&lt;random&gt;</code>, <code>static_assert</code>.</td></tr>
<tr><td><b>C++14</b></td><td><code>std::make_unique</code>, generic lambdas, chrono literals (<code>1s</code>, <code>500ms</code>).</td></tr>
<tr><td><b>C++17</b></td><td><code>&lt;filesystem&gt;</code>, <code>std::string_view</code>, <code>std::optional</code>, <code>std::variant</code>, <code>std::from_chars</code>/<code>std::to_chars</code>, <code>std::scoped_lock</code>, structured bindings, <code>if constexpr</code>, fold expressions, <code>std::set::extract</code>, the <code>_v</code> type traits.</td></tr>
<tr><td><b>C++20</b></td><td><code>std::jthread</code> and <code>std::stop_token</code>, <code>std::latch</code>, <code>std::barrier</code>, <code>std::counting_semaphore</code>, <code>std::span</code>, <code>std::format</code>, chrono calendar dates, ranges, <code>starts_with</code>/<code>ends_with</code>, <code>std::endian</code>, <code>std::bit_cast</code>, designated initializers, <code>char8_t</code>.</td></tr>
</table></div>
<p>Compilers: the examples were built and run with GCC 14 on RHEL 10. The C++20 examples need a standard library with <code>std::format</code>, <code>std::jthread</code> and the chrono calendar: GCC 13 or later, Visual Studio 2022, or Clang 18 or later with libc++. Set the standard with <code>-std=c++20</code>, <code>/std:c++20</code> or <code>CMAKE_CXX_STANDARD 20</code>.</p>

<h2 id="map">Transition tables</h2>
<p>Each row is a DataReel 6.4 class or call, its modern replacement and the standard that has it. Every example page lists the rows that apply to its legacy program.</p>
%(tables)s

<h2 id="gotchas">Differences that bite</h2>
<ul>
<li><b>Building DataReel 6.4 itself with C++20.</b> C++20 removed <code>operator&gt;&gt;(std::istream&amp;, char*)</code> (P0487R1), which <code>UString</code>'s stream input used. DataReel 6.4.3 fixes <code>src/ustring.cpp</code> so the library builds with <code>-std=c++20</code> as well as C++17; the CMake build still defaults to C++17.</li>
<li><b>rfind of an empty string.</b> <code>std::string::rfind("")</code> returns <code>size()</code>; <code>gxString::FindLast("")</code> returns -1. Check the pattern first when you port FindLast() calls.</li>
<li><b>A position past the end throws.</b> <code>substr()</code>, <code>erase()</code> and <code>insert()</code> throw <code>std::out_of_range</code> for a start position past the end (a count past the end is clamped). gxString clamped or ignored those.</li>
<li><b>from_chars stops at junk.</b> <code>std::from_chars</code> parses "12ab" as 12 and points at "ab": check that the whole text was used, as the examples do.</li>
<li><b>No forced cancel.</b> <code>std::jthread</code> asks a thread to stop; it does not kill it. Threads that block in a system call must wait with a timeout (select(), poll(), <code>wait_for()</code>) and check their stop token.</li>
<li><b>A joinable std::thread must not be destroyed.</b> It calls <code>std::terminate()</code>. Join it, detach it, or use <code>std::jthread</code>.</li>
<li><b>Thread arguments are copied.</b> The legacy condition example passes the address of its loop counter to five threads, so they can see the same number; <code>std::thread(worker, i)</code> gives each thread its own copy (use <code>std::ref</code> to share on purpose).</li>
<li><b>DatabaseKeyB copies.</b> The base class copy keeps the other object's <code>db_key</code> pointer. A key class with its own key bytes must define its copy constructor and assignment to point at its own bytes (see <a href="examples/database_btree.html">database_btree</a>).</li>
<li><b>right_child belongs to the B-tree.</b> It is a child node address, not a place for the object address: put the object address in the key data (see <a href="examples/database_pod.html">database_pod</a>).</li>
<li><b>BtreeNode holds order-1 keys.</b> <code>InsertDatabaseKey()</code> does not check: test <code>IsFull()</code> first (see <a href="examples/database_btree_node.html">database_btree_node</a>).</li>
<li><b>Raw structs on disk.</b> Anything written with <code>Write(&amp;rec, sizeof rec)</code> must be trivially copyable and keep its size: say so with <code>static_assert(std::is_trivially_copyable_v&lt;Record&gt;)</code> and <code>static_assert(sizeof(Record) == N)</code>, and pad explicitly.</li>
<li><b>windows.h and std::min.</b> The DataReel headers include <code>windows.h</code> on Windows, whose <code>min</code> and <code>max</code> macros break <code>std::min(a, b)</code> and <code>std::numeric_limits&lt;T&gt;::max()</code>. Define <code>NOMINMAX</code> for the whole program (the examples' CMakeLists.txt does), or write <code>(std::min)(a, b)</code>.</li>
<li><b>Unicode conversion.</b> <code>std::codecvt</code> and <code>std::wstring_convert</code> are deprecated since C++17; keep UTF-8 in <code>std::string</code> and convert at the platform boundary.</li>
<li><b>Networking is still not standard.</b> Keep gxSocket and gxSSL (or DataReel 7). Do not trade a checked DataReel parser for an unchecked hand-written one: the modern parser examples were fuzzed, and the fuzzer found a bounds bug in the first version of one of them.</li>
</ul>

<h2 id="build">Building and testing the examples</h2>
<p>The examples have their own CMake project, which builds the 6.4.3 library from the parent folder with the same standard:</p>
<pre class="dr-code">cmake -S examples_modern -B build-modern -DCMAKE_BUILD_TYPE=Release   # C++20 by default
cmake --build build-modern -j
cmake -S examples_modern -B build-modern17 -DCMAKE_CXX_STANDARD=17   # the C++17 subset</pre>
<p>Add <code>-DDATAREEL7_FEATURES_DIR=/path/to/datareel-7.4</code> (7.4 or later) for the vector index, vector client and replication examples. <code>examples_modern/run_modern_tests.sh [DATAREEL7_DIR]</code> builds every example with each standard from its minimum to C++20 (C++11 and C++14 directly with the compiler, C++17 and C++20 with CMake) and runs every C++20 program as a self test. Standard-library-only examples also build alone, for example <code>g++ -std=c++11 -pthread examples_modern/threads/condition/modern.cpp</code>.</p>
<p>Tested on 11/30/2026 on RHEL 10.3 with GCC 14.4 and OpenSSL 3.5, with the DataReel 7.5 source tree for the 7.x features. On Windows 11 with Visual Studio 2026 (Schannel) the 6.4.3 library builds with C++17 and C++20, and the 69 examples that are not marked POSIX and do not need the 7.x features build with C++20 and pass (the three TLS examples with .pem files made with openssl, since Schannel cannot make keys). Programs marked POSIX use Linux or UNIX calls.</p>
"""


def main():
    logdir = sys.argv[1] if len(sys.argv) > 1 else ""
    examples = collect()
    os.makedirs(os.path.join(OUT, "examples"), exist_ok=True)
    for i, ex in enumerate(examples):
        prev = examples[i - 1] if i > 0 else None
        nxt = examples[i + 1] if i + 1 < len(examples) else None
        with open(os.path.join(OUT, "examples", ex["name"] + ".html"), "w", encoding="utf-8") as f:
            f.write(example_page(ex, logdir, prev, nxt))
    with open(os.path.join(OUT, "examples.html"), "w", encoding="utf-8") as f:
        f.write(examples_index(examples))
    with open(os.path.join(OUT, "index.html"), "w", encoding="utf-8") as f:
        f.write(guide(examples))
    print("wrote %d example pages, examples.html and index.html in %s" % (len(examples), os.path.relpath(OUT, TOP)))


if __name__ == "__main__":
    main()
