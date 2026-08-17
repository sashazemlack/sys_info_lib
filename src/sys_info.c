#if !defined(_WIN32) && !defined(__APPLE__)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#endif
#include "sys_info.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SI_MAX 2048
#define SI_FIELD 160

struct si_info {
    int os_type;
    char os_name[SI_FIELD];
    char version[SI_FIELD];
    char version2[SI_FIELD];
    char additional[SI_FIELD];
};

static char *si_dup(const char *s)
{
    size_t n;
    char *out;

    if (!s)
        return NULL;
    n = strlen(s) + 1;
    out = (char *)malloc(n);
    if (!out)
        return NULL;
    memcpy(out, s, n);
    return out;
}

static int si_append(char *buf, size_t cap, size_t *used, const char *fmt, ...)
{
    va_list ap;
    int n;
    size_t left;

    if (*used >= cap)
        return -1;
    left = cap - *used;
    va_start(ap, fmt);
    n = vsnprintf(buf + *used, left, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= left)
        return -1;
    *used += (size_t)n;
    return 0;
}

static void si_copy(char *dst, size_t n, const char *src)
{
    if (!dst || n == 0)
        return;
    snprintf(dst, n, "%s", src ? src : "");
}

static int si_append_json_str(char *buf, size_t cap, size_t *used, const char *s)
{
    const unsigned char *p;

    if (si_append(buf, cap, used, "\"") != 0)
        return -1;
    for (p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"' || *p == '\\') {
            if (si_append(buf, cap, used, "\\%c", *p) != 0)
                return -1;
        } else if (*p == '\n') {
            if (si_append(buf, cap, used, "\\n") != 0)
                return -1;
        } else if (*p == '\r') {
            if (si_append(buf, cap, used, "\\r") != 0)
                return -1;
        } else if (*p == '\t') {
            if (si_append(buf, cap, used, "\\t") != 0)
                return -1;
        } else if (*p < 0x20) {
            if (si_append(buf, cap, used, "\\u%04x", *p) != 0)
                return -1;
        } else {
            if (si_append(buf, cap, used, "%c", *p) != 0)
                return -1;
        }
    }
    return si_append(buf, cap, used, "\"");
}

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>

typedef LONG(WINAPI *RtlGetVersion_fn)(OSVERSIONINFOW *);

static int si_is_wine(void)
{
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");

    return ntdll != NULL && GetProcAddress(ntdll, "wine_get_version") != NULL;
}

static int si_wide_to_utf8(const wchar_t *w, char *out, size_t out_n)
{
    int n;

    if (!w || !out || out_n == 0)
        return -1;
    n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)out_n, NULL, NULL);
    return n > 0 ? 0 : -1;
}

static int si_reg_open_cv(HKEY *key)
{
    return RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                         L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                         0, KEY_READ | KEY_WOW64_64KEY, key) == ERROR_SUCCESS
               ? 0
               : -1;
}

static int si_reg_sz(HKEY key, const wchar_t *name, char *out, size_t out_n)
{
    wchar_t wbuf[256];
    DWORD type = 0;
    DWORD size = sizeof(wbuf);

    if (RegQueryValueExW(key, name, NULL, &type, (LPBYTE)wbuf, &size) != ERROR_SUCCESS)
        return -1;
    if (type != REG_SZ && type != REG_EXPAND_SZ)
        return -1;
    if (size >= sizeof(wbuf))
        wbuf[255] = L'\0';
    return si_wide_to_utf8(wbuf, out, out_n);
}

static int si_reg_dword(HKEY key, const wchar_t *name, DWORD *out)
{
    DWORD type = 0;
    DWORD size = sizeof(*out);
    DWORD value = 0;

    if (RegQueryValueExW(key, name, NULL, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS)
        return -1;
    if (type != REG_DWORD)
        return -1;
    *out = value;
    return 0;
}

static int si_is_server(HKEY key)
{
    char type[64];

    if (si_reg_sz(key, L"InstallationType", type, sizeof(type)) == 0) {
        if (_stricmp(type, "Client") == 0)
            return 0;
        if (strstr(type, "Server") != NULL)
            return 1;
    }
    if (si_reg_sz(key, L"ProductName", type, sizeof(type)) == 0) {
        if (strstr(type, "Server") != NULL)
            return 1;
    }
    return 0;
}

static const char *si_windows_family(DWORD major, DWORD minor, DWORD build, int server)
{
    if (major >= 10) {
        if (server) {
            if (build >= 26100)
                return "Windows Server 2025";
            if (build >= 25398)
                return "Windows Server 23H2";
            if (build >= 20348)
                return "Windows Server 2022";
            if (build >= 17763)
                return "Windows Server 2019";
            if (build >= 14393)
                return "Windows Server 2016";
            return "Windows Server";
        }
        /* Windows 11 still reports NT 10.0; build 22000 is the cutoff. */
        if (build >= 22000)
            return "Windows 11";
        return "Windows 10";
    }
    if (major == 6) {
        if (minor == 3)
            return server ? "Windows Server 2012 R2" : "Windows 8.1";
        if (minor == 2)
            return server ? "Windows Server 2012" : "Windows 8";
        if (minor == 1)
            return server ? "Windows Server 2008 R2" : "Windows 7";
        if (minor == 0)
            return server ? "Windows Server 2008" : "Windows Vista";
    }
    if (major == 5) {
        if (minor == 2)
            return server ? "Windows Server 2003" : "Windows XP x64";
        if (minor == 1)
            return "Windows XP";
    }
    return "Windows";
}

static const char *si_edition_from_id(const char *id)
{
    static const struct {
        const char *id;
        const char *name;
    } map[] = {
        {"Core", "Home"},
        {"CoreN", "Home N"},
        {"CoreSingleLanguage", "Home Single Language"},
        {"CoreCountrySpecific", "Home China"},
        {"Professional", "Pro"},
        {"ProfessionalN", "Pro N"},
        {"ProfessionalEducation", "Pro Education"},
        {"ProfessionalWorkstation", "Pro for Workstations"},
        {"Enterprise", "Enterprise"},
        {"EnterpriseN", "Enterprise N"},
        {"EnterpriseS", "LTSC"},
        {"EnterpriseSN", "LTSC N"},
        {"IoTEnterprise", "IoT Enterprise"},
        {"IoTEnterpriseS", "IoT LTSC"},
        {"IoTEnterpriseK", "IoT Enterprise"},
        {"Education", "Education"},
        {"EducationN", "Education N"},
        {"PPIPro", "Team"},
        {"Cloud", "S"},
        {"CloudN", "S N"},
        {"CloudEdition", "SE"},
        {"ServerRdsh", "Enterprise multi-session"},
        {"ServerStandard", "Standard"},
        {"ServerDatacenter", "Datacenter"},
        {"ServerSolution", "Server"},
    };
    size_t i;

    if (!id || !id[0])
        return NULL;
    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (_stricmp(id, map[i].id) == 0)
            return map[i].name;
    }
    return id;
}

static const char *si_edition_from_product_type(DWORD type)
{
    switch (type) {
    case 0x00000002: /* PRODUCT_HOME_BASIC */
    case 0x00000003: /* PRODUCT_HOME_PREMIUM */
    case 0x00000065: /* PRODUCT_CORE */
        return "Home";
    case 0x00000005: /* PRODUCT_HOME_BASIC_N */
    case 0x0000001A: /* PRODUCT_HOME_PREMIUM_N */
    case 0x00000062: /* PRODUCT_CORE_N */
        return "Home N";
    case 0x00000063: /* PRODUCT_CORE_COUNTRYSPECIFIC */
        return "Home China";
    case 0x00000064: /* PRODUCT_CORE_SINGLELANGUAGE */
        return "Home Single Language";
    case 0x00000030: /* PRODUCT_PROFESSIONAL */
    case 0x00000006: /* PRODUCT_BUSINESS */
        return "Pro";
    case 0x00000031: /* PRODUCT_PROFESSIONAL_N */
    case 0x00000010: /* PRODUCT_BUSINESS_N */
        return "Pro N";
    case 0x000000A1: /* PRODUCT_PROFESSIONAL_WORKSTATION */
        return "Pro for Workstations";
    case 0x00000004: /* PRODUCT_ENTERPRISE */
        return "Enterprise";
    case 0x0000001B: /* PRODUCT_ENTERPRISE_N */
        return "Enterprise N";
    case 0x0000007D: /* PRODUCT_ENTERPRISE_S */
        return "LTSC";
    case 0x0000007E: /* PRODUCT_ENTERPRISE_S_N */
        return "LTSC N";
    case 0x00000079: /* PRODUCT_EDUCATION */
        return "Education";
    case 0x0000007A: /* PRODUCT_EDUCATION_N */
        return "Education N";
    case 0x00000007: /* PRODUCT_STANDARD_SERVER */
        return "Standard";
    case 0x00000008: /* PRODUCT_DATACENTER_SERVER */
        return "Datacenter";
    default:
        return NULL;
    }
}

static void si_windows_edition(const char *edition_id, DWORD major, DWORD minor,
                              char *out, size_t out_n)
{
    const char *mapped;
    DWORD product = 0;

    out[0] = '\0';
    mapped = si_edition_from_id(edition_id);
    if (mapped && mapped[0]) {
        snprintf(out, out_n, "%s", mapped);
        return;
    }
    if (GetProductInfo(major, minor, 0, 0, &product)) {
        mapped = si_edition_from_product_type(product);
        if (mapped) {
            snprintf(out, out_n, "%s", mapped);
            return;
        }
    }
}

static int si_rtl_version(DWORD *major, DWORD *minor, DWORD *build)
{
    HMODULE ntdll;
    RtlGetVersion_fn rtl;
    OSVERSIONINFOW vi;
    FARPROC proc;
    union {
        FARPROC proc;
        RtlGetVersion_fn fn;
    } conv;

    ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll)
        return -1;
    proc = GetProcAddress(ntdll, "RtlGetVersion");
    if (!proc)
        return -1;
    conv.proc = proc;
    rtl = conv.fn;
    memset(&vi, 0, sizeof(vi));
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (rtl(&vi) != 0)
        return -1;
    *major = vi.dwMajorVersion;
    *minor = vi.dwMinorVersion;
    *build = vi.dwBuildNumber;
    return 0;
}

static int si_collect(struct si_info *out)
{
    HKEY key = NULL;
    DWORD major = 0, minor = 0, build = 0, ubr = 0;
    int server;
    char display[32];
    char edition_id[64];
    const char *family;

    if (si_rtl_version(&major, &minor, &build) != 0)
        return -1;

    display[0] = '\0';
    edition_id[0] = '\0';
    if (si_reg_open_cv(&key) == 0) {
        DWORD reg_major = 0, reg_minor = 0, reg_build = 0;
        char build_s[32];

        if (si_reg_dword(key, L"CurrentMajorVersionNumber", &reg_major) == 0)
            major = reg_major;
        if (si_reg_dword(key, L"CurrentMinorVersionNumber", &reg_minor) == 0)
            minor = reg_minor;
        if (si_reg_sz(key, L"CurrentBuildNumber", build_s, sizeof(build_s)) == 0)
            reg_build = (DWORD)strtoul(build_s, NULL, 10);
        else if (si_reg_sz(key, L"CurrentBuild", build_s, sizeof(build_s)) == 0)
            reg_build = (DWORD)strtoul(build_s, NULL, 10);
        if (reg_build != 0)
            build = reg_build;

        if (si_reg_sz(key, L"DisplayVersion", display, sizeof(display)) != 0)
            (void)si_reg_sz(key, L"ReleaseId", display, sizeof(display));

        (void)si_reg_sz(key, L"EditionID", edition_id, sizeof(edition_id));
        (void)si_reg_dword(key, L"UBR", &ubr);
        server = si_is_server(key);
        RegCloseKey(key);
    } else {
        server = 0;
    }

    family = si_windows_family(major, minor, build, server);

    out->os_type = SYS_INFO_OS_WINDOWS;
    snprintf(out->os_name, sizeof(out->os_name), "%s %s",
             si_is_wine() ? "Wine" : "Microsoft", family);
    if (ubr != 0)
        snprintf(out->version, sizeof(out->version), "%lu.%lu.%lu.%lu",
                 (unsigned long)major, (unsigned long)minor, (unsigned long)build,
                 (unsigned long)ubr);
    else
        snprintf(out->version, sizeof(out->version), "%lu.%lu.%lu",
                 (unsigned long)major, (unsigned long)minor, (unsigned long)build);
    si_copy(out->version2, sizeof(out->version2), display);
    si_windows_edition(edition_id, major, minor, out->additional, sizeof(out->additional));
    return 0;
}

#elif defined(__APPLE__)

#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <TargetConditionals.h>

static const char *si_macos_name(int major, int minor)
{
    if (major <= 10) {
        switch (minor) {
        case 15:
            return "Catalina";
        case 14:
            return "Mojave";
        case 13:
            return "High Sierra";
        case 12:
            return "Sierra";
        case 11:
            return "El Capitan";
        case 10:
            return "Yosemite";
        default:
            return NULL;
        }
    }
    switch (major) {
    case 11:
        return "Big Sur";
    case 12:
        return "Monterey";
    case 13:
        return "Ventura";
    case 14:
        return "Sonoma";
    case 15:
        return "Sequoia";
    case 26:
        return "Tahoe";
    default:
        return NULL;
    }
}

static int si_sysctl_str(const char *name, char *out, size_t out_n)
{
    size_t n = out_n;

    if (sysctlbyname(name, out, &n, NULL, 0) != 0 || n == 0)
        return -1;
    if (n < out_n)
        out[n] = '\0';
    else
        out[out_n - 1] = '\0';
    return 0;
}

static int si_collect(struct si_info *out)
{
    char product[64];
    char build[64];
    struct utsname uts;
    int major = 0, minor = 0;
    const char *codename;
    const char *os_label = "macOS";

#if defined(TARGET_OS_IOS) && TARGET_OS_IOS
    os_label = "iOS";
#elif defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
    os_label = "iOS";
#endif

    product[0] = '\0';
    build[0] = '\0';
    (void)si_sysctl_str("kern.osproductversion", product, sizeof(product));
    (void)si_sysctl_str("kern.osversion", build, sizeof(build));

    if (uname(&uts) != 0)
        memset(&uts, 0, sizeof(uts));

    if (product[0] != '\0')
        (void)sscanf(product, "%d.%d", &major, &minor);

    out->os_type = SYS_INFO_OS_MACOS;
    si_copy(out->os_name, sizeof(out->os_name), os_label);

    codename = NULL;
    if (strcmp(os_label, "macOS") == 0)
        codename = si_macos_name(major, minor);

    if (codename && product[0] != '\0')
        snprintf(out->version2, sizeof(out->version2), "%s %s", codename, product);
    else if (codename)
        si_copy(out->version2, sizeof(out->version2), codename);
    else
        si_copy(out->version2, sizeof(out->version2), product);

    si_copy(out->additional, sizeof(out->additional), build);

    if (uts.release[0] != '\0' && uts.machine[0] != '\0')
        snprintf(out->version, sizeof(out->version), "Darwin %s %s",
                 uts.release, uts.machine);
    else if (uts.release[0] != '\0')
        snprintf(out->version, sizeof(out->version), "Darwin %s", uts.release);
    else
        out->version[0] = '\0';
    return 0;
}

#else /* POSIX: Linux, BSD, ... */

#include <sys/utsname.h>
#include <strings.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/socket.h>
#ifdef __linux__
#include <linux/netlink.h>
#include <linux/sock_diag.h>
#include <linux/unix_diag.h>
#endif

static int si_nonempty(const char *s)
{
    return s != NULL && s[0] != '\0';
}

static int si_eq_i(const char *a, const char *b)
{
    return a && b && strcasecmp(a, b) == 0;
}

static void si_desktop(char *out, size_t n)
{
    const char *env;

    env = getenv("XDG_CURRENT_DESKTOP");
    if (si_nonempty(env)) {
        snprintf(out, n, "%s", env);
        return;
    }
    if (si_nonempty(getenv("HYPRLAND_INSTANCE_SIGNATURE"))) {
        snprintf(out, n, "Hyprland");
        return;
    }
    if (si_nonempty(getenv("SWAYSOCK"))) {
        snprintf(out, n, "Sway");
        return;
    }
    if (si_nonempty(getenv("NIRI_SOCKET"))) {
        snprintf(out, n, "niri");
        return;
    }
    if (si_nonempty(getenv("I3SOCK"))) {
        snprintf(out, n, "i3");
        return;
    }
    if (si_nonempty(getenv("KDE_FULL_SESSION"))) {
        snprintf(out, n, "KDE");
        return;
    }
    if (si_nonempty(getenv("GNOME_DESKTOP_SESSION_ID")) ||
        si_nonempty(getenv("GNOME_SHELL_SESSION_MODE"))) {
        snprintf(out, n, "GNOME");
        return;
    }
    env = getenv("DESKTOP_SESSION");
    if (si_nonempty(env)) {
        snprintf(out, n, "%s", env);
        return;
    }
    env = getenv("GDMSESSION");
    if (si_nonempty(env)) {
        snprintf(out, n, "%s", env);
        return;
    }
    snprintf(out, n, "none");
}

#ifdef __linux__

#define SI_MAX_FDS 256
#define SI_MAX_USOCK 4096
#define SI_UNIX_NAME 108

struct si_usock {
    unsigned int ino;
    unsigned int peer;
    char name[SI_UNIX_NAME];
};

static int si_nla_ok(const struct nlattr *nla, int remaining)
{
    return remaining >= (int)sizeof(*nla) && nla->nla_len >= sizeof(*nla) &&
           nla->nla_len <= remaining;
}

static void si_copy_unix_name(char *dst, size_t dst_n, const char *src, int src_n)
{
    size_t n;

    if (dst_n == 0)
        return;
    dst[0] = '\0';
    if (!src || src_n <= 0)
        return;
    if (src[0] == '\0') {
        dst[0] = '@';
        n = (size_t)src_n - 1;
        if (n > dst_n - 2)
            n = dst_n - 2;
        memcpy(dst + 1, src + 1, n);
        dst[1 + n] = '\0';
        return;
    }
    n = (size_t)src_n;
    if (n > dst_n - 1)
        n = dst_n - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int si_unix_diag_dump(struct si_usock *tab, int max)
{
    int fd, count = 0, done = 0;
    struct {
        struct nlmsghdr nlh;
        struct unix_diag_req req;
    } req;
    char buf[32768];

    fd = socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_SOCK_DIAG);
    if (fd < 0)
        return -1;

    memset(&req, 0, sizeof(req));
    req.nlh.nlmsg_len = sizeof(req);
    req.nlh.nlmsg_type = SOCK_DIAG_BY_FAMILY;
    req.nlh.nlmsg_flags = NLM_F_REQUEST | NLM_F_DUMP;
    req.req.sdiag_family = AF_UNIX;
    req.req.udiag_states = ~0U;
    req.req.udiag_show = UDIAG_SHOW_NAME | UDIAG_SHOW_PEER;

    if (send(fd, &req, sizeof(req), 0) < 0) {
        close(fd);
        return -1;
    }

    while (!done) {
        ssize_t nr;
        struct nlmsghdr *h;
        int rem;

        nr = recv(fd, buf, sizeof(buf), 0);
        if (nr < 0) {
            if (errno == EINTR)
                continue;
            close(fd);
            return count > 0 ? count : -1;
        }
        if (nr == 0)
            break;

        rem = (int)nr;
        for (h = (struct nlmsghdr *)buf; NLMSG_OK(h, rem); h = NLMSG_NEXT(h, rem)) {
            struct unix_diag_msg *msg;
            struct nlattr *nla;
            int alen;
            struct si_usock *slot;

            if (h->nlmsg_type == NLMSG_DONE) {
                done = 1;
                break;
            }
            if (h->nlmsg_type == NLMSG_ERROR) {
                done = 1;
                break;
            }
            if (h->nlmsg_type != SOCK_DIAG_BY_FAMILY)
                continue;
            if (count >= max)
                continue;

            msg = (struct unix_diag_msg *)NLMSG_DATA(h);
            if (msg->udiag_family != AF_UNIX)
                continue;

            slot = &tab[count];
            memset(slot, 0, sizeof(*slot));
            slot->ino = msg->udiag_ino;

            nla = (struct nlattr *)((char *)msg + NLMSG_ALIGN(sizeof(*msg)));
            alen = (int)(h->nlmsg_len - NLMSG_LENGTH(sizeof(*msg)));
            while (si_nla_ok(nla, alen)) {
                unsigned short type = nla->nla_type;
                char *data = (char *)nla + NLA_HDRLEN;
                int dlen = (int)nla->nla_len - NLA_HDRLEN;
                int step = NLA_ALIGN(nla->nla_len);

                if (dlen >= 0 && type == UNIX_DIAG_NAME)
                    si_copy_unix_name(slot->name, sizeof(slot->name), data, dlen);
                else if (dlen >= (int)sizeof(unsigned int) && type == UNIX_DIAG_PEER)
                    memcpy(&slot->peer, data, sizeof(unsigned int));

                nla = (struct nlattr *)((char *)nla + step);
                alen -= step;
            }
            count++;
        }
    }

    close(fd);
    return count;
}

static const struct si_usock *si_usock_find(const struct si_usock *tab, int n,
                                            unsigned int ino)
{
    int i;

    for (i = 0; i < n; i++) {
        if (tab[i].ino == ino)
            return &tab[i];
    }
    return NULL;
}

static const char *si_usock_resolved_name(const struct si_usock *tab, int n,
                                          unsigned int ino)
{
    const struct si_usock *self = si_usock_find(tab, n, ino);
    const struct si_usock *peer;

    if (!self)
        return "";
    if (self->name[0] != '\0')
        return self->name;
    if (self->peer == 0)
        return "";
    peer = si_usock_find(tab, n, self->peer);
    if (peer && peer->name[0] != '\0')
        return peer->name;
    return "";
}

static int si_self_sockets(unsigned int *inos, int *fds, int max)
{
    DIR *dir;
    struct dirent *de;
    int n = 0;

    dir = opendir("/proc/self/fd");
    if (!dir)
        return 0;
    while ((de = readdir(dir)) != NULL && n < max) {
        char link[64], tgt[64], *end;
        unsigned int ino;
        int fd;
        ssize_t r;

        fd = (int)strtol(de->d_name, &end, 10);
        if (end == de->d_name || *end != '\0' || fd < 0)
            continue;
        snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
        r = readlink(link, tgt, sizeof(tgt) - 1);
        if (r < 0)
            continue;
        tgt[r] = '\0';
        if (sscanf(tgt, "socket:[%u]", &ino) != 1)
            continue;
        inos[n] = ino;
        fds[n] = fd;
        n++;
    }
    closedir(dir);
    return n;
}

static int si_path_is_wayland(const char *p)
{
    const char *base;

    if (!si_nonempty(p))
        return 0;
    if (p[0] == '@')
        p++;
    if (strstr(p, "/wayland-") != NULL)
        return 1;
    base = strrchr(p, '/');
    base = base ? base + 1 : p;
    return strncmp(base, "wayland", 7) == 0;
}

static int si_path_is_x11(const char *p)
{
    if (!si_nonempty(p))
        return 0;
    if (p[0] == '@')
        p++;
    return strstr(p, ".X11-unix/") != NULL;
}

static int si_pid_comm_starts(pid_t pid, const char *prefix)
{
    char path[64], comm[32];
    FILE *f;
    size_t n, plen;

    snprintf(path, sizeof path, "/proc/%ld/comm", (long)pid);
    f = fopen(path, "r");
    if (!f)
        return 0;
    if (!fgets(comm, sizeof comm, f)) {
        fclose(f);
        return 0;
    }
    fclose(f);
    n = strlen(comm);
    if (n > 0 && comm[n - 1] == '\n')
        comm[n - 1] = '\0';
    plen = strlen(prefix);
    return strncmp(comm, prefix, plen) == 0;
}

static int si_x11_peer_is_xwayland(const int *fds, const unsigned int *inos, int nfds,
                                   const struct si_usock *tab, int ntab)
{
    int i;

    for (i = 0; i < nfds; i++) {
        const char *name = si_usock_resolved_name(tab, ntab, inos[i]);
        char fdpath[64];
        int dupfd;
        struct ucred cred;
        socklen_t len = sizeof(cred);

        if (!si_path_is_x11(name))
            continue;
        snprintf(fdpath, sizeof fdpath, "/proc/self/fd/%d", fds[i]);
        dupfd = open(fdpath, O_RDONLY | O_CLOEXEC);
        if (dupfd < 0)
            continue;
        if (getsockopt(dupfd, SOL_SOCKET, SO_PEERCRED, &cred, &len) != 0 ||
            cred.pid <= 0) {
            close(dupfd);
            continue;
        }
        close(dupfd);
        if (si_pid_comm_starts(cred.pid, "Xwayland"))
            return 1;
        if (si_pid_comm_starts(cred.pid, "Xorg") ||
            si_pid_comm_starts(cred.pid, "Xephyr") ||
            si_pid_comm_starts(cred.pid, "Xvfb"))
            return 0;
    }
    return -1;
}

#endif /* __linux__ */

static void si_display(char *out, size_t n)
{
#ifdef __linux__
    unsigned int inos[SI_MAX_FDS];
    int fds[SI_MAX_FDS];
    int nfds, ntab, i, has_wayland = 0, has_x11 = 0, xwayland;
    struct si_usock *tab;

    nfds = si_self_sockets(inos, fds, SI_MAX_FDS);
    tab = (struct si_usock *)malloc(sizeof(*tab) * SI_MAX_USOCK);
    if (tab && nfds > 0)
        ntab = si_unix_diag_dump(tab, SI_MAX_USOCK);
    else
        ntab = -1;

    if (tab && ntab > 0) {
        for (i = 0; i < nfds; i++) {
            const char *name = si_usock_resolved_name(tab, ntab, inos[i]);
            if (si_path_is_wayland(name))
                has_wayland = 1;
            else if (si_path_is_x11(name))
                has_x11 = 1;
        }
    }

    if (has_wayland) {
        snprintf(out, n, "wayland");
        free(tab);
        return;
    }
    if (has_x11) {
        xwayland = si_x11_peer_is_xwayland(fds, inos, nfds, tab, ntab);
        free(tab);
        if (xwayland == 1 ||
            (xwayland < 0 && (si_eq_i(getenv("XDG_SESSION_TYPE"), "wayland") ||
                              si_nonempty(getenv("WAYLAND_DISPLAY")))))
            snprintf(out, n, "xwayland");
        else
            snprintf(out, n, "x11");
        return;
    }
    free(tab);
    out[0] = '\0';
#else
    const char *session = getenv("XDG_SESSION_TYPE");
    const char *wayland = getenv("WAYLAND_DISPLAY");
    const char *x11 = getenv("DISPLAY");

    if (si_eq_i(session, "wayland") || si_nonempty(wayland))
        snprintf(out, n, "wayland");
    else if (si_nonempty(x11) || si_eq_i(session, "x11"))
        snprintf(out, n, "x11");
    else
        out[0] = '\0';
#endif
}

static int si_collect(struct si_info *out)
{
    struct utsname uts;
    char de[128];
    char display[64];

    if (uname(&uts) != 0)
        return -1;

    si_desktop(de, sizeof(de));
    si_display(display, sizeof(display));

    out->os_type = SYS_INFO_OS_LINUX;
    si_copy(out->os_name, sizeof(out->os_name), uts.sysname);
    si_copy(out->version, sizeof(out->version), uts.release);
    si_copy(out->version2, sizeof(out->version2), de);
    si_copy(out->additional, sizeof(out->additional), display);
    return 0;
}

#endif

static int si_format_text(const struct si_info *in, char *buf, size_t cap)
{
    size_t used = 0;

    if (si_append(buf, cap, &used, "%s", in->os_name) != 0)
        return -1;

    if (in->os_type == SYS_INFO_OS_LINUX) {
        if (in->version[0] != '\0' &&
            si_append(buf, cap, &used, " %s", in->version) != 0)
            return -1;
        if (in->version2[0] != '\0' &&
            si_append(buf, cap, &used, "; %s", in->version2) != 0)
            return -1;
        if (in->additional[0] != '\0' &&
            si_append(buf, cap, &used, "; %s", in->additional) != 0)
            return -1;
        return 0;
    }

    if (in->os_type == SYS_INFO_OS_MACOS) {
        if (in->version2[0] != '\0' &&
            si_append(buf, cap, &used, " %s", in->version2) != 0)
            return -1;
        if (in->additional[0] != '\0' &&
            si_append(buf, cap, &used, " (%s)", in->additional) != 0)
            return -1;
        if (in->version[0] != '\0' &&
            si_append(buf, cap, &used, "; %s", in->version) != 0)
            return -1;
        return 0;
    }

    if (in->os_type == SYS_INFO_OS_WINDOWS) {
        if (in->additional[0] != '\0' &&
            si_append(buf, cap, &used, " %s", in->additional) != 0)
            return -1;
        if (in->version2[0] != '\0' &&
            si_append(buf, cap, &used, " %s", in->version2) != 0)
            return -1;
        if (in->version[0] != '\0' &&
            si_append(buf, cap, &used, " %s", in->version) != 0)
            return -1;
        return 0;
    }

    if (in->version[0] != '\0' &&
        si_append(buf, cap, &used, " %s", in->version) != 0)
        return -1;
    if (in->version2[0] != '\0' &&
        si_append(buf, cap, &used, " %s", in->version2) != 0)
        return -1;
    if (in->additional[0] != '\0' &&
        si_append(buf, cap, &used, "; %s", in->additional) != 0)
        return -1;
    return 0;
}

static int si_format_json(const struct si_info *in, char *buf, size_t cap, int pretty)
{
    size_t used = 0;
    const char *nl = pretty ? "\n" : "";
    const char *i1 = pretty ? "  " : "";
    const char *i2 = pretty ? "    " : "";
    const char *col = pretty ? ": " : ":";
    const char *sep = pretty ? ",\n" : ",";

    if (si_append(buf, cap, &used, "{%s%s\"os_type\"%s%d%s", nl, i1, col, in->os_type,
                  sep) != 0)
        return -1;
    if (si_append(buf, cap, &used, "%s\"details\"%s{%s", i1, col, nl) != 0)
        return -1;
    if (si_append(buf, cap, &used, "%s\"os_name\"%s", i2, col) != 0 ||
        si_append_json_str(buf, cap, &used, in->os_name) != 0)
        return -1;
    if (si_append(buf, cap, &used, "%s%s\"version\"%s", sep, i2, col) != 0 ||
        si_append_json_str(buf, cap, &used, in->version) != 0)
        return -1;
    if (si_append(buf, cap, &used, "%s%s\"version2\"%s", sep, i2, col) != 0 ||
        si_append_json_str(buf, cap, &used, in->version2) != 0)
        return -1;
    if (si_append(buf, cap, &used, "%s%s\"additional\"%s", sep, i2, col) != 0 ||
        si_append_json_str(buf, cap, &used, in->additional) != 0)
        return -1;
    return si_append(buf, cap, &used, "%s%s}%s}", nl, i1, nl);
}

char *sys_info_get(int json)
{
    struct si_info info;
    char tmp[SI_MAX];

    memset(&info, 0, sizeof(info));
    if (si_collect(&info) != 0)
        return NULL;
    tmp[0] = '\0';
    if (json <= 0) {
        if (si_format_text(&info, tmp, sizeof(tmp)) != 0 || tmp[0] == '\0')
            return NULL;
    } else {
        if (si_format_json(&info, tmp, sizeof(tmp), json >= 2) != 0 || tmp[0] == '\0')
            return NULL;
    }
    return si_dup(tmp);
}

void sys_info_free(char *info)
{
    free(info);
}
