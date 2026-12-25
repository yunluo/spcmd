/*
 * SPCMD - System Power Command Tool
 * A command-line tool developed in C, compatible with Windows XP/7/10/11
 * Reference NirCmd: http://www.nirsoft.net/utils/nircmd.html
 *
 * Features:
 * - System screenshot
 * - Create desktop shortcuts
 * - Configure auto-start (system/user level)
 * - Information popups (normal/topmost/custom large popups)
 * - Create system services
 * - Create scheduled tasks
 * - Restart specified processes
 */

//==============================================================================
// 版本信息
//==============================================================================
#define SPCMD_VERSION "7.9.0.0"

//==============================================================================
// 预处理宏定义
//==============================================================================
#define _WIN32_IE 0x0500
#define COBJMACROS
#define INITGUID
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8

//==============================================================================
// 头文件包含
//==============================================================================
#include "ini.h"
#include "stb_image_write.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <objbase.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <errno.h>
#include <time.h>
#include <tlhelp32.h>

//==============================================================================
// 基本类型定义
//==============================================================================
#ifndef BOOL
#define BOOL int
#endif

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

// 资源ID定义
#define IDI_ICON1 101

//==============================================================================
// 常量定义
//==============================================================================

//==============================================================================
// 结构体定义
//==============================================================================
// 参数定义结构体
typedef struct {
  const char *name;  // 参数名称
  char *value;       // 参数值
  BOOL is_required;  // 是否必填
  BOOL has_been_set; // 是否已设置
} ParamDefinition;

// 参数上下文结构体
typedef struct {
  ParamDefinition *params; // 参数定义数组
  int param_count;         // 参数数量
  BOOL parse_error;        // 是否出现未知参数
} ParamContext;

// 进程ID列表结构体
typedef struct {
  DWORD *pids;
  int count;
  int capacity;
} ProcessIdList;

// 自定义弹窗结构体
typedef struct {
  char *text;
  int fontSize;
  COLORREF bgColor;
  COLORREF textColor;
  BOOL modal;
  BOOL noDrag;
  BOOL bold;
  UINT codePage;
  char *onClickCommand;
} WindowParams;

// 命令结构定义
typedef struct {
  const char *name;
  union {
    void (*handler)(int argc, char *argv[]);    // 常规命令
    int (*handler_ret)(int argc, char *argv[]); // 带退出码的命令（returns_value=1）
  } fn;
  int returns_value;
} Command;

//==============================================================================
// 函数声明 - 命令处理
//==============================================================================
int handle_command(int argc, char *argv[]);
void cmd_screenshot(int argc, char *argv[]);
void cmd_shortcut(int argc, char *argv[]);
void cmd_autorun(int argc, char *argv[]);
void cmd_infoboxtop(int argc, char *argv[]);
void cmd_qboxtop(int argc, char *argv[]);
void cmd_task(int argc, char *argv[]);
void cmd_restart(int argc, char *argv[]);
int cmd_kill_restart(int argc, char *argv[]);
void cmd_window(int argc, char *argv[]);
void cmd_notify(int argc, char *argv[]);
void cmd_config(int argc, char *argv[]);
int cmd_process(int argc, char *argv[]);
int cmd_get_hwnd_by_exe(int argc, char *argv[]);
void cmd_tray(int argc, char *argv[]);
void cmd_floating(int argc, char *argv[]);
void cmd_timesync(int argc, char *argv[]);
void cmd_ipc(int argc, char *argv[]);

//==============================================================================
// 函数声明 - 参数解析
//==============================================================================
ParamContext *create_param_context(ParamDefinition *param_defs, int count);
BOOL parse_parameters(ParamContext *context, int argc, char *argv[], int start_arg);
const char *get_param_value(ParamContext *context, const char *param_name);
int get_param_int_value(ParamContext *context, const char *param_name, int default_value);
BOOL is_param_set(ParamContext *context, const char *param_name);
BOOL check_required_params(ParamContext *context);
void free_param_context(ParamContext *context);

//==============================================================================
// 函数声明 - 系统功能
//==============================================================================
BOOL IsRunAsAdmin();
BOOL ElevatePrivileges(int argc, char *argv[]);
BOOL GetStartupPath(BOOL forAllUsers, char *path, int pathSize);
BOOL GetStartupPathW(BOOL forAllUsers, WCHAR *path, int pathSize);
BOOL GetWindowsVersionSafe(DWORD *major, DWORD *minor);
char *resolve_system_variables(const char *input);
void cmd_getenv(int argc, char *argv[]);

// High #5修复：安全的字符串转整数函数声明
static int safe_strtoi(const char *str, int min_val, int max_val, int default_val);

//==============================================================================
// 函数声明 - 进程操作
//==============================================================================
int find_process_by_name(const char *processName, DWORD *processId);
int find_process_by_keyword(const char *keyword, DWORD *processId);
BOOL kill_process_by_name(const char *processName);
ProcessIdList *get_pids_by_exe_name(const char *exeName);

//==============================================================================
// 函数声明 - 文件操作
//==============================================================================
void save_as_base64_data(const char *bitmap_data, DWORD data_size, const char *filename);
int save_bitmap_as_format(HBITMAP hBitmap, HDC hScreenDC, const char *filename,
                          const char *format, int quality, BOOL quiet);
char *base64_encode(const unsigned char *data, size_t input_length, size_t *output_length);

//==============================================================================
// 命令表
//==============================================================================
Command command_table[] = {
    {"screenshot", {.handler = cmd_screenshot}, 0},
    {"shortcut", {.handler = cmd_shortcut}, 0},
    {"autorun", {.handler = cmd_autorun}, 0},
    {"infoboxtop", {.handler = cmd_infoboxtop}, 0},
    {"qboxtop", {.handler = cmd_qboxtop}, 0},
    {"window", {.handler = cmd_window}, 0},
    {"task", {.handler = cmd_task}, 0},
    {"restart", {.handler = cmd_restart}, 0},
    {"kill_restart", {.handler_ret = cmd_kill_restart}, 1},
    {"notify", {.handler = cmd_notify}, 0},
    {"config", {.handler = cmd_config}, 0},
    {"process", {.handler_ret = cmd_process}, 1},
    {"get_hwnd_by_exe", {.handler_ret = cmd_get_hwnd_by_exe}, 1},
    {"tray", {.handler = cmd_tray}, 0},
    {"floating", {.handler = cmd_floating}, 0},
    {"timesync", {.handler = cmd_timesync}, 0},
    {"ipc", {.handler = cmd_ipc}, 0},
    {"getenv", {.handler = cmd_getenv}, 0},
    {NULL, {NULL}, 0}
};

//==============================================================================
// 函数实现 - 系统版本检测
//==============================================================================
typedef LONG (WINAPI *RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

BOOL GetWindowsVersionSafe(DWORD *major, DWORD *minor) {
  // 优先使用RtlGetVersion（不受manifest限制）
  HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
  if (hNtdll) {
    RtlGetVersionPtr pRtlGetVersion = (RtlGetVersionPtr)GetProcAddress(hNtdll, "RtlGetVersion");
    if (pRtlGetVersion) {
      RTL_OSVERSIONINFOW osvi = {0};
      osvi.dwOSVersionInfoSize = sizeof(osvi);
      if (pRtlGetVersion(&osvi) == 0) {
        *major = osvi.dwMajorVersion;
        *minor = osvi.dwMinorVersion;
        return TRUE;
      }
    }
  }
  // 回退到GetVersionEx（XP兼容）
  OSVERSIONINFO osvi = {0};
  osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
  #if defined(_MSC_VER)
    #pragma warning(suppress: 4996)
  #elif defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  #endif
  if (GetVersionEx(&osvi)) {
  #if defined(__GNUC__)
    #pragma GCC diagnostic pop
  #endif
    *major = osvi.dwMajorVersion;
    *minor = osvi.dwMinorVersion;
    return TRUE;
  }
  return FALSE;
}

//==============================================================================
// 安全的字符串转整数函数 - High #5修复
//==============================================================================
static int safe_strtoi(const char *str, int min_val, int max_val, int default_val) {
  if (!str || *str == '\0') {
    return default_val;
  }
  
  // 使用strtol替代atoi，便于检测错误
  char *endptr = NULL;
  errno = 0;
  long value = strtol(str, &endptr, 10);
  
  // 检查转换错误
  if (errno != 0 || endptr == str || *endptr != '\0') {
    // 转换失败或包含无效字符
    return default_val;
  }
  
  // 检查范围
  if (value < min_val) {
    return min_val;
  }
  if (value > max_val) {
    return max_val;
  }
  
  return (int)value;
}

//==============================================================================
// UTF-8 与 UTF-16 转换辅助（命令行参数统一为 UTF-8，Win32 W API 需要 UTF-16）
// 返回堆内存，调用方负责 free；失败返回 NULL
//==============================================================================
static wchar_t *u8_to_w(const char *s) {
  if (!s)
    return NULL;
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
  if (!w)
    return NULL;
  MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
  return w;
}

static char *w_to_u8(const wchar_t *s) {
  if (!s)
    return NULL;
  int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
  if (n <= 0)
    return NULL;
  char *u = (char *)malloc((size_t)n);
  if (!u)
    return NULL;
  WideCharToMultiByte(CP_UTF8, 0, s, -1, u, n, NULL, NULL);
  return u;
}

// 读取整个文件并按 UTF-8 返回（无 BOM 的 ANSI 文件转成 UTF-8；失败返回 NULL）
static char *read_file_utf8(const char *path, size_t *out_len, BOOL *had_bom) {
  if (out_len)
    *out_len = 0;
  if (had_bom)
    *had_bom = FALSE;

  WCHAR *wpath = u8_to_w(path);
  if (!wpath)
    return NULL;
  HANDLE hFile = CreateFileW(wpath, GENERIC_READ,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  free(wpath);
  if (hFile == INVALID_HANDLE_VALUE)
    return NULL;

  LARGE_INTEGER fsize;
  if (!GetFileSizeEx(hFile, &fsize) || fsize.QuadPart < 0 ||
      fsize.QuadPart > 64 * 1024 * 1024) {
    CloseHandle(hFile);
    return NULL;
  }
  size_t size = (size_t)fsize.QuadPart;
  char *raw = (char *)malloc(size + 1);
  if (!raw) {
    CloseHandle(hFile);
    return NULL;
  }
  DWORD total = 0;
  while (total < size) {
    DWORD got = 0;
    if (!ReadFile(hFile, raw + total, (DWORD)(size - total), &got, NULL) ||
        got == 0) {
      free(raw);
      CloseHandle(hFile);
      return NULL;
    }
    total += got;
  }
  CloseHandle(hFile);
  raw[size] = '\0';

  if (size >= 3 && (unsigned char)raw[0] == 0xEF &&
      (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
    if (had_bom)
      *had_bom = TRUE;
    if (out_len)
      *out_len = size;
    return raw; // 保留 BOM 供 ini_parse_string 识别
  }

  // 无 BOM：先判断是否已是合法 UTF-8，否则按系统 ANSI 代码页转为 UTF-8
  int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw,
                                 (int)size, NULL, 0);
  if (wlen > 0) {
    if (out_len)
      *out_len = size;
    return raw;
  }
  int ansiWlen = MultiByteToWideChar(CP_ACP, 0, raw, (int)size, NULL, 0);
  if (ansiWlen <= 0) {
    free(raw);
    return NULL;
  }
  WCHAR *wbuf = (WCHAR *)malloc((size_t)ansiWlen * sizeof(WCHAR));
  if (!wbuf) {
    free(raw);
    return NULL;
  }
  MultiByteToWideChar(CP_ACP, 0, raw, (int)size, wbuf, ansiWlen);
  int u8len = WideCharToMultiByte(CP_UTF8, 0, wbuf, ansiWlen, NULL, 0, NULL,
                                  NULL);
  if (u8len < 0) {
    free(raw);
    free(wbuf);
    return NULL;
  }
  char *u8 = (char *)malloc((size_t)u8len + 1);
  if (!u8) {
    free(raw);
    free(wbuf);
    return NULL;
  }
  WideCharToMultiByte(CP_UTF8, 0, wbuf, ansiWlen, u8, u8len, NULL, NULL);
  free(raw);
  free(wbuf);
  u8[u8len] = '\0';
  if (out_len)
    *out_len = (size_t)u8len;
  return u8;
}

// 以 UTF-8 写入整个文件（可选 BOM）
static BOOL write_file_utf8(const char *path, const char *data, size_t len,
                            BOOL with_bom) {
  WCHAR *wpath = u8_to_w(path);
  if (!wpath)
    return FALSE;
  HANDLE hFile = CreateFileW(wpath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, NULL);
  free(wpath);
  if (hFile == INVALID_HANDLE_VALUE)
    return FALSE;

  DWORD written = 0;
  BOOL ok = TRUE;
  if (with_bom) {
    unsigned char bom[] = {0xEF, 0xBB, 0xBF};
    if (!WriteFile(hFile, bom, 3, &written, NULL) || written != 3)
      ok = FALSE;
  }
  if (ok && len > 0) {
    if (!WriteFile(hFile, data, (DWORD)len, &written, NULL) ||
        written != (DWORD)len)
      ok = FALSE;
  }
  if (!CloseHandle(hFile))
    ok = FALSE;
  return ok;
}

// 命令处理函数为 void，失败时置 1；handle_command 统一作为退出码返回
static int g_cmd_rc = 0;

// 文件是否存在（UTF-8 路径，内部 W API，避免中文路径误判）
static BOOL file_exists_u8(const char *path) {
  if (!path || !*path)
    return FALSE;
  WCHAR *w = u8_to_w(path);
  if (!w)
    return FALSE;
  BOOL exists = GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
  free(w);
  return exists;
}

// 启动一个外部命令（窗口 on-click / 托盘菜单用）：
// .bat/.cmd 需要经 cmd.exe /c 执行，其余直接用 CreateProcessW；
// 命令文本来自本进程命令行，调用方已决定要执行它
static BOOL launch_shell_command_utf8(const char *command, BOOL hidden) {
  if (!command || !*command)
    return FALSE;

  // 提取首个 token（支持带引号路径）判断是否为批处理
  const char *p = command;
  while (*p == ' ' || *p == '\t')
    p++;
  const char *tok_start = p;
  if (*p == '"') {
    tok_start = p + 1;
    p++;
    while (*p && *p != '"')
      p++;
  } else {
    while (*p && *p != ' ' && *p != '\t')
      p++;
  }
  size_t tok_len = (size_t)(p - tok_start);
  BOOL is_batch = (tok_len >= 4 &&
                   _strnicmp(tok_start + tok_len - 4, ".bat", 4) == 0) ||
                  (tok_len >= 4 &&
                   _strnicmp(tok_start + tok_len - 4, ".cmd", 4) == 0);

  WCHAR *cmdW = u8_to_w(command);
  if (!cmdW)
    return FALSE;

  WCHAR cmdLine[4096];
  if (is_batch) {
    // /d /s /c ""<command>"：/s 会去掉最外层引号，command 原样交给 cmd 解析，
    // 兼容带引号路径与参数
    if (_snwprintf(cmdLine, 4095, L"cmd.exe /d /s /c \"\"%ls\"", cmdW) < 0) {
      free(cmdW);
      return FALSE;
    }
  } else {
    wcsncpy(cmdLine, cmdW, 4095);
    cmdLine[4095] = L'\0';
  }
  free(cmdW);

  STARTUPINFOW si = {0};
  PROCESS_INFORMATION pi = {0};
  si.cb = sizeof(si);
  DWORD flags = 0;
  if (hidden) {
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    flags = CREATE_NO_WINDOW;
  }

  BOOL ok = CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, flags, NULL, NULL,
                           &si, &pi);
  if (ok) {
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
  }
  return ok;
}

//==============================================================================
// 安全校验辅助函数 - H1修复：防止system()命令注入
//==============================================================================

// 检查字符串是否包含cmd命令注入危险字符（引号、管道、重定向、环境变量展开、控制字符等）
static BOOL contains_cmd_metachar(const char *s) {
  if (!s)
    return FALSE;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '%' || c == '&' || c == '<' || c == '>' ||
        c == '|' || c == '^' || c < 0x20) {
      return TRUE;
    }
  }
  return FALSE;
}

// 校验 HH:MM / H:MM 时间格式（供 schtasks /st 使用）
static BOOL is_valid_hhmm(const char *s) {
  if (!s)
    return FALSE;
  size_t len = strlen(s);
  if (len != 4 && len != 5) // H:MM 或 HH:MM
    return FALSE;
  size_t colon = (len == 4) ? 1 : 2;
  if (s[colon] != ':')
    return FALSE;
  for (size_t i = 0; i < len; i++) {
    if (i == colon)
      continue;
    if (s[i] < '0' || s[i] > '9')
      return FALSE;
  }
  int h = 0, m = 0;
  for (size_t i = 0; i < colon; i++)
    h = h * 10 + (s[i] - '0');
  for (size_t i = colon + 1; i < len; i++)
    m = m * 10 + (s[i] - '0');
  return h <= 23 && m <= 59;
}

// 校验 YYYY-MM-DD 日期格式及合法日历日期（供 schtasks /sd 使用）
static BOOL is_valid_yyyymmdd(const char *s) {
  if (!s)
    return FALSE;
  if (strlen(s) != 10)
    return FALSE;
  for (size_t i = 0; i < 10; i++) {
    if (i == 4 || i == 7) {
      if (s[i] != '-')
        return FALSE;
    } else if (s[i] < '0' || s[i] > '9') {
      return FALSE;
    }
  }
  int y = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 +
          (s[3] - '0');
  int m = (s[5] - '0') * 10 + (s[6] - '0');
  int d = (s[8] - '0') * 10 + (s[9] - '0');
  if (m < 1 || m > 12)
    return FALSE;
  static const int mdays[] = {31, 28, 31, 30, 31, 30,
                              31, 31, 30, 31, 30, 31};
  int maxd = mdays[m - 1];
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0))
    maxd = 29;
  return d >= 1 && d <= maxd;
}

//==============================================================================
// 函数实现 - 程序入口
//==============================================================================
int WINAPI WinMain(HINSTANCE _hInstance, HINSTANCE _hPrevInstance,
                   LPSTR _lpCmdLine, int _nCmdShow) {
  // L5修复：移除srand死代码（uuid命令删除后已无rand()调用方）

  // GUI子系统(-mwindows)下，未重定向时printf输出不可见：
  // 附加到父进程控制台并接管stdout/stderr，使命令行交互可见；
  // 输出已重定向到文件/管道时标准句柄有效，跳过以免破坏重定向
  {
    HANDLE hStdout = GetStdHandle(STD_OUTPUT_HANDLE);
    if ((hStdout == NULL || hStdout == INVALID_HANDLE_VALUE) &&
        AttachConsole(ATTACH_PARENT_PROCESS)) {
      freopen("CONOUT$", "w", stdout);
      freopen("CONOUT$", "w", stderr);
    }
  }

  // 初始化Winsock
  WSADATA wsaData;
  int wsaInit = WSAStartup(MAKEWORD(2, 2), &wsaData);
  if (wsaInit != 0) {
    printf("Error: Failed to initialize Winsock\n");
    return 1;
  }

  // 避免未使用参数警告
  (void)_hInstance;
  (void)_hPrevInstance;
  (void)_lpCmdLine;
  (void)_nCmdShow;
  // 声明变量
  int argc = 0;
  char **argv = NULL;
  LPWSTR *argvW = NULL;

  // 获取命令行参数
  argvW = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argvW == NULL) {
    // 如果无法获取命令行参数，至少要有一个参数（程序名）
    argc = 1;
    argv = (char **)malloc(sizeof(char *));
    if (!argv) {
      printf("Error: Memory allocation failed\n");
      return 1;
    }
    // M3修复：不能free()字符串字面量，必须复制到堆上
    argv[0] = _strdup("spcmd.exe");
    if (!argv[0]) {
      free(argv);
      printf("Error: Memory allocation failed\n");
      return 1;
    }
  } else {
    // 转换宽字符参数为多字节字符（使用UTF-8编码，解决跨地区乱码问题）
    argv = (char **)malloc(argc * sizeof(char *));
    if (!argv) {
      printf("Error: Memory allocation failed\n");
      LocalFree(argvW);
      return 1;
    }
    for (int i = 0; i < argc; i++) {
      int len =
          WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, NULL, 0, NULL, NULL);
      argv[i] = (char *)malloc(len * sizeof(char));
      if (!argv[i]) {
        printf("Error: Memory allocation failed\n");
        // 清理已分配的内存
        for (int j = 0; j < i; j++) {
          free(argv[j]);
        }
        free(argv);
        LocalFree(argvW);
        return 1;
      }
      WideCharToMultiByte(CP_UTF8, 0, argvW[i], -1, argv[i], len, NULL, NULL);
    }
    // 释放系统分配的宽字符参数
    LocalFree(argvW);
  }

  // 如果没有参数，直接返回
  if (argc < 2) {
    MessageBoxA(NULL,
                "SPCMD - System Power Command Tool\n"
                "Version: " SPCMD_VERSION "\n\n"
                "Usage: spcmd.exe [command] [options]",
                "INFO", MB_OK | MB_ICONINFORMATION);
    // 释放内存
    for (int i = 0; i < argc; i++) {
      free(argv[i]);
    }
    free(argv);

    return 0;
  }

  // 处理命令
  int exitCode = handle_command(argc, argv);

  // 释放内存
  for (int i = 0; i < argc; i++) {
    free(argv[i]);
  }
  free(argv);

  // 清理Winsock
  WSACleanup();

  return exitCode;
}

int handle_command(int argc, char *argv[]) {
  // 创建解析后的参数数组
  char **resolved_argv = (char **)malloc(argc * sizeof(char *));
  if (!resolved_argv) {
    printf("Error: Memory allocation failed\n");
    return 1;
  }

  // 解析所有参数中的系统变量
  for (int i = 0; i < argc; i++) {
    resolved_argv[i] = resolve_system_variables(argv[i]);
    if (!resolved_argv[i]) {
      resolved_argv[i] = _strdup(argv[i]);
      if (!resolved_argv[i]) {
        // 内存分配失败，释放之前分配的内存并返回
        for (int j = 0; j < i; j++) {
          free(resolved_argv[j]);
        }
        free(resolved_argv);
        printf("Error: Memory allocation failed\n");
        return 1;
      }
    }
  }

  // 使用命令表查找并执行命令 - 优化的命令分派机制
  const char *command_name = resolved_argv[1];
  BOOL command_found = FALSE;
  // 带返回值命令（process/get_hwnd_by_exe）的退出码；统一走末尾的释放路径返回
  int command_result = 0;

  // High #1修复：验证命令名称长度（防止恶意输入）
  // 合法命令名长度范围：至少1个字符，最多64个字符
  size_t cmd_len = strnlen(command_name, 256);
  if (cmd_len == 0 || cmd_len > 64) {
    printf("Error: Invalid command name length\n");
    for (int i = 0; i < argc; i++) {
      if (resolved_argv[i]) {
        free(resolved_argv[i]);
      }
    }
    free(resolved_argv);
    return 1;
  }

  for (int i = 0; command_table[i].name != NULL; i++) {
    if (strcmp(command_table[i].name, command_name) == 0) {
      command_found = TRUE;

      // 带返回值的命令取其退出码；常规命令失败时通过 g_cmd_rc 上报
      if (command_table[i].returns_value) {
        command_result = command_table[i].fn.handler_ret(argc, resolved_argv);
      } else {
        g_cmd_rc = 0;
        command_table[i].fn.handler(argc, resolved_argv);
        command_result = g_cmd_rc;
      }

      break;
    }
  }

   // 处理未知命令
  if (!command_found) {
    // High #2修复：使用明确的格式字符串（防止格式化字符串漏洞）
    fprintf(stdout, "Unknown command: %s\n", command_name);
  }

  // 释放解析后的参数数组
  for (int i = 0; i < argc; i++) {
    if (resolved_argv[i]) {
      free(resolved_argv[i]);
    }
  }
  free(resolved_argv);

  // L2修复：未知命令返回非零退出码，便于脚本判断
  if (!command_found) {
    return 1;
  }
  return command_result;
}

// L11修复：确保文件名扩展名与目标格式一致（按最后一个扩展名精确匹配）
// 旧实现用strstr做任意位置子串匹配，"a.png.bak"会被误判为已有.png扩展名
// 规则：最后扩展名与目标一致（ext1或兼容的ext2）→保持不变；
//       是其它已知图片扩展名→替换；无扩展名/未知扩展名→追加
static void ensure_file_extension(char *filename, size_t filename_size,
                                  const char *ext1, const char *ext2) {
  char *dot = strrchr(filename, '.');
  if (dot && _stricmp(dot, ext1) == 0)
    return;
  if (dot && ext2 && _stricmp(dot, ext2) == 0)
    return;
  if (dot && (_stricmp(dot, ".bmp") == 0 || _stricmp(dot, ".png") == 0 ||
              _stricmp(dot, ".jpg") == 0 || _stricmp(dot, ".jpeg") == 0)) {
    strncpy(dot, ext1, filename_size - (size_t)(dot - filename) - 1);
    filename[filename_size - 1] = '\0';
    return;
  }
  strncat(filename, ext1, filename_size - strlen(filename) - 1);
}

void cmd_screenshot(int argc, char *argv[]) {
  // L12修复：支持--h/--help（此前会直接执行截图）
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd screenshot [--save=path|base64] [--format=png|bmp|jpg] [--quality=1-100] [--base64=file]\n");
      return;
    }
  }

  // Get screen DC
  HDC hScreenDC = GetDC(NULL);
  if (hScreenDC == NULL) {
    printf("Error: Unable to get screen device context\n");
    g_cmd_rc = 1;
    return;
  }

  // Get screen dimensions
  int screenWidth = GetDeviceCaps(hScreenDC, HORZRES);
  int screenHeight = GetDeviceCaps(hScreenDC, VERTRES);

  // Create compatible memory DC
  HDC hMemoryDC = CreateCompatibleDC(hScreenDC);
  if (hMemoryDC == NULL) {
    printf("Error: Unable to create memory device context\n");
    ReleaseDC(NULL, hScreenDC);
    g_cmd_rc = 1;
    return;
  }

  // Create bitmap
  HBITMAP hBitmap =
      CreateCompatibleBitmap(hScreenDC, screenWidth, screenHeight);
  if (hBitmap == NULL) {
    printf("Error: Unable to create bitmap\n");
    DeleteDC(hMemoryDC);
    ReleaseDC(NULL, hScreenDC);
    g_cmd_rc = 1;
    return;
  }

  // Select bitmap to memory DC
  HBITMAP hOldBitmap = (HBITMAP)SelectObject(hMemoryDC, hBitmap);

  // Capture full screen (default behavior)
  // 修复：检查BitBlt返回值；XP上CAPTUREBLT会引起鼠标闪烁，仅Vista+启用以包含分层窗口
  {
    DWORD btMajor = 0, btMinor = 0;
    GetWindowsVersionSafe(&btMajor, &btMinor);
    DWORD rasterOp = SRCCOPY;
    if (!(btMajor == 5 && btMinor == 1)) {
      rasterOp |= CAPTUREBLT;
    }
    if (!BitBlt(hMemoryDC, 0, 0, screenWidth, screenHeight, hScreenDC, 0, 0,
                rasterOp)) {
      printf("Error: BitBlt failed (error=%lu)\n", GetLastError());
      // 先把旧位图选回内存DC，否则 hBitmap 仍被选中，DeleteObject 会失败泄漏
      SelectObject(hMemoryDC, hOldBitmap);
      DeleteObject(hBitmap);
      DeleteDC(hMemoryDC);
      ReleaseDC(NULL, hScreenDC);
      g_cmd_rc = 1;
      return;
    }
  }

  // Restore old bitmap
  SelectObject(hMemoryDC, hOldBitmap);

  // Generate filename and format
  char filename[MAX_PATH] = "screenshot.jpg";
  char format[10] = "jpg";              // default format
  BOOL format_explicit = FALSE;         // F1修复：标记用户是否显式指定--format
  char base64_filename[MAX_PATH] = {0}; // for base64 encoded data
  BOOL save_as_base64 = FALSE;
  BOOL output_base64_to_console = FALSE; // Flag for --save=base64
  int quality = 100;                     // default quality

  // 使用统一的参数解析框架
  ParamDefinition param_defs[] = {{"save", NULL, FALSE, FALSE},
                                  {"format", NULL, FALSE, FALSE},
                                  {"base64", NULL, FALSE, FALSE},
                                  {"quality", NULL, FALSE, FALSE}};

  ParamContext *context = create_param_context(param_defs, 4);
  if (!context) {
    printf("Error: Failed to create parameter context\n");
    // 清理资源
    DeleteObject(hBitmap);
    DeleteDC(hMemoryDC);
    ReleaseDC(NULL, hScreenDC);
    g_cmd_rc = 1;
    return;
  }

  // 解析参数
  parse_parameters(context, argc, argv, 2);
  if (context->parse_error) {
    free_param_context(context);
    DeleteObject(hBitmap);
    DeleteDC(hMemoryDC);
    ReleaseDC(NULL, hScreenDC);
    g_cmd_rc = 1;
    return;
  }

  // 获取参数值
  const char *save_value = get_param_value(context, "save");
  if (save_value) {
    if (strcmp(save_value, "base64") == 0) {
      // Special case: output base64 to console
      output_base64_to_console = TRUE;
    } else {
      // Normal case: save to file
      strncpy(filename, save_value, MAX_PATH - 1);
      filename[MAX_PATH - 1] = '\0';
    }
  }

  const char *format_value = get_param_value(context, "format");
  if (format_value) {
    strncpy(format, format_value, sizeof(format) - 1);
    format[sizeof(format) - 1] = '\0';
    format_explicit = TRUE;
  }

  const char *base64_value = get_param_value(context, "base64");
  if (base64_value) {
    strncpy(base64_filename, base64_value, MAX_PATH - 1);
    base64_filename[MAX_PATH - 1] = '\0';
    save_as_base64 = TRUE;
  }

  const char *quality_value = get_param_value(context, "quality");
  if (quality_value) {
    quality = safe_strtoi(quality_value, 1, 100, 90);
  }

  // 释放参数上下文
  free_param_context(context);

  // Handle base64 encoded data save to file
  if (save_as_base64) {
    // Save as base64 encoded data to file
    BITMAP bmp;
    GetObject(hBitmap, sizeof(BITMAP), &bmp);

    BITMAPINFOHEADER bi = {0};
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = bmp.bmWidth;
    bi.biHeight = bmp.bmHeight;
    bi.biPlanes = 1;
    bi.biBitCount = 24;
    bi.biCompression = BI_RGB;

    DWORD dwBmpSize =
        ((bmp.bmWidth * bi.biBitCount + 31) / 32) * 4 * bmp.bmHeight;

    HANDLE hDIB = GlobalAlloc(GHND, dwBmpSize);
    // M4修复：检查GlobalAlloc/GlobalLock返回值
    if (!hDIB) {
      printf("Error: Memory allocation failed\n");
      DeleteObject(hBitmap);
      DeleteDC(hMemoryDC);
      ReleaseDC(NULL, hScreenDC);
      g_cmd_rc = 1;
      return;
    }
    char *lpbitmap = (char *)GlobalLock(hDIB);
    if (!lpbitmap) {
      printf("Error: Memory allocation failed\n");
      GlobalFree(hDIB);
      DeleteObject(hBitmap);
      DeleteDC(hMemoryDC);
      ReleaseDC(NULL, hScreenDC);
      g_cmd_rc = 1;
      return;
    }

    // 检查GetDIBits的返回值
    int getDIBitsResult =
        GetDIBits(hScreenDC, hBitmap, 0, (UINT)bmp.bmHeight, lpbitmap,
                  (BITMAPINFO *)&bi, DIB_RGB_COLORS);
    if (getDIBitsResult == 0 || (DWORD)getDIBitsResult == GDI_ERROR) {
      printf("Error: Failed to get DIB bits\n");
      GlobalUnlock(hDIB);
      GlobalFree(hDIB);
      // 清理资源并返回
      DeleteObject(hBitmap);
      DeleteDC(hMemoryDC);
      ReleaseDC(NULL, hScreenDC);
      g_cmd_rc = 1;
      return;
    }

    // Save as base64 encoded data to file
    save_as_base64_data(lpbitmap, dwBmpSize, base64_filename);

    // Clean up resources
    GlobalUnlock(hDIB);
    GlobalFree(hDIB);
  }
  // Handle base64 encoded data output to console
  else if (output_base64_to_console) {
    // Save bitmap to memory first with the specified format
    // L11修复：使用系统临时目录生成唯一临时文件，避免固定名并发冲突与污染当前目录
    char temp_filename[MAX_PATH] = {0};
    char temp_dir[MAX_PATH] = {0};
    if (GetTempPathA(MAX_PATH, temp_dir) == 0 ||
        GetTempFileNameA(temp_dir, "spcmd", 0, temp_filename) == 0) {
      printf("Error: Failed to create temporary file name (error=%lu)\n",
             GetLastError());
      DeleteObject(hBitmap);
      DeleteDC(hMemoryDC);
      ReleaseDC(NULL, hScreenDC);
      g_cmd_rc = 1;
      return;
    }
    int result =
        save_bitmap_as_format(hBitmap, hScreenDC, temp_filename, format,
                              quality, TRUE); // 安静模式，不输出日志

    if (result) {
      // Read the saved file and encode it to base64
      HANDLE hFile = CreateFileA(temp_filename, GENERIC_READ, 0, NULL,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
      if (hFile != INVALID_HANDLE_VALUE) {
        DWORD file_size = GetFileSize(hFile, NULL);
        if (file_size != INVALID_FILE_SIZE) {
          char *file_data = (char *)malloc(file_size);
          if (file_data != NULL) {
            DWORD bytes_read;
            if (ReadFile(hFile, file_data, file_size, &bytes_read, NULL) &&
                bytes_read == file_size) {
              // Encode the file data to base64
              size_t encoded_length;
              char *base64_data = base64_encode(
                  (const unsigned char *)file_data, file_size, &encoded_length);

              if (base64_data != NULL) {
                // Output the base64 data to console
                printf("%s", base64_data);
                free(base64_data);
              }
            }
            free(file_data);
          }
        }
        CloseHandle(hFile);
      } else {
        // 临时文件创建失败
        printf("Error: Failed to create temporary file %s\n", temp_filename);
        g_cmd_rc = 1;
      }

      // Delete the temporary file
      DeleteFileA(temp_filename);
    } else {
      // save_bitmap_as_format失败
      printf("Error: Failed to save bitmap as format\n");
      DeleteFileA(temp_filename); // L11修复：失败路径同样清理临时文件
      g_cmd_rc = 1;
    }
  } else {
    // Save bitmap in the specified format
    // Ensure filename has correct extension
    // F1修复：未指定--format时从文件名扩展名推断格式（x.png保存PNG内容），
    // 不再让默认jpg覆盖用户明确命名的扩展名；无扩展名/未知扩展名仍为jpg
    if (!format_explicit) {
      char *ext_dot = strrchr(filename, '.');
      if (ext_dot && _stricmp(ext_dot, ".png") == 0)
        strncpy(format, "png", sizeof(format) - 1);
      else if (ext_dot && (_stricmp(ext_dot, ".jpg") == 0 ||
                           _stricmp(ext_dot, ".jpeg") == 0))
        strncpy(format, "jpg", sizeof(format) - 1);
      else if (ext_dot && _stricmp(ext_dot, ".bmp") == 0)
        strncpy(format, "bmp", sizeof(format) - 1);
    }
    // L11修复：按最后一个扩展名精确匹配
    if (strcmp(format, "png") == 0 || strcmp(format, "PNG") == 0) {
      ensure_file_extension(filename, MAX_PATH, ".png", NULL);
    } else if (strcmp(format, "jpg") == 0 || strcmp(format, "JPG") == 0 ||
               strcmp(format, "jpeg") == 0 || strcmp(format, "JPEG") == 0) {
      ensure_file_extension(filename, MAX_PATH, ".jpg", ".jpeg");
    } else {
      ensure_file_extension(filename, MAX_PATH, ".bmp", NULL);
      // Use "bmp" as format for the save function
      strncpy(format, "bmp", 4);
      format[3] = '\0';
    }

    // Use the new helper function to save the bitmap
    if (!save_bitmap_as_format(hBitmap, hScreenDC, filename, format, quality,
                               FALSE)) {
      g_cmd_rc = 1;
    }
  }

  // Clean up resources
  DeleteObject(hBitmap);
  DeleteDC(hMemoryDC);
  ReleaseDC(NULL, hScreenDC);
}

// 校验快捷方式名称只能是单个文件名（禁止路径分隔符/穿越），防止写出目标目录
static BOOL is_valid_entry_name(const char *name) {
  if (!name || name[0] == '\0')
    return FALSE;
  if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
    return FALSE;
  for (const char *p = name; *p; p++) {
    if (*p == '\\' || *p == '/' || *p == ':' || (unsigned char)*p < 0x20)
      return FALSE;
  }
  return TRUE;
}

void cmd_shortcut(int argc, char *argv[]) {
  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd shortcut --target=path [--name=name] [--desc=description] [--icon=iconpath] [--workdir=dir]\n");
      return;
    }
  }

  // Check required parameters
  char targetPath[MAX_PATH] = {0};
  char shortcutName[MAX_PATH] = {0};
  char description[MAX_PATH] = {0};
  char iconPath[MAX_PATH] = {0};
  char workingDir[MAX_PATH] = {0};

  BOOL hasTarget = FALSE;

  // Parse parameters
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--target=", 9) == 0) {
      strncpy(targetPath, argv[i] + 9, MAX_PATH - 1);
      targetPath[MAX_PATH - 1] = '\0';
      hasTarget = TRUE;
    } else if (strncmp(argv[i], "--name=", 7) == 0) {
      strncpy(shortcutName, argv[i] + 7, MAX_PATH - 1);
      shortcutName[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--desc=", 7) == 0) {
      strncpy(description, argv[i] + 7, MAX_PATH - 1);
      description[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--icon=", 7) == 0) {
      strncpy(iconPath, argv[i] + 7, MAX_PATH - 1);
      iconPath[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--workdir=", 10) == 0) {
      strncpy(workingDir, argv[i] + 10, MAX_PATH - 1);
      workingDir[MAX_PATH - 1] = '\0';
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // Check required parameters
  if (!hasTarget || targetPath[0] == '\0') {
    printf("Error: Target program path must be specified (--target=path)\n");
    g_cmd_rc = 1;
    return;
  }

  // If shortcut name is not specified, use target filename
  if (strlen(shortcutName) == 0) {
    char *fileName = strrchr(targetPath, '\\');
    if (fileName != NULL) {
      strncpy(shortcutName, fileName + 1, MAX_PATH - 1);
      shortcutName[MAX_PATH - 1] = '\0';
    } else {
      strncpy(shortcutName, targetPath, MAX_PATH - 1);
      shortcutName[MAX_PATH - 1] = '\0';
    }

    // Remove extension
    char *dot = strrchr(shortcutName, '.');
    if (dot != NULL) {
      *dot = '\0';
    }
  }

  if (!is_valid_entry_name(shortcutName)) {
    printf("Error: Invalid shortcut name: %s\n", shortcutName);
    g_cmd_rc = 1;
    return;
  }

  // Add .lnk extension (avoid duplicating if caller already supplied it)
  char finalName[MAX_PATH];
  if (strlen(shortcutName) >= 4 &&
      _strnicmp(shortcutName + strlen(shortcutName) - 4, ".lnk", 4) == 0)
    snprintf(finalName, MAX_PATH, "%s", shortcutName);
  else
    snprintf(finalName, MAX_PATH, "%s.lnk", shortcutName);

  // Get desktop path (wide)
  WCHAR desktopPathW[MAX_PATH];
  HRESULT hr = SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY, NULL,
                                SHGFP_TYPE_CURRENT, desktopPathW);
  if (FAILED(hr)) {
    printf("Error: Unable to get desktop path (hr=0x%08lX)\n", (unsigned long)hr);
    g_cmd_rc = 1;
    return;
  }

  char *desktopPath = w_to_u8(desktopPathW);
  WCHAR *finalNameW = u8_to_w(finalName);
  WCHAR *targetW = u8_to_w(targetPath);
  WCHAR *workDirW = workingDir[0] ? u8_to_w(workingDir) : NULL;
  WCHAR *descW = description[0] ? u8_to_w(description) : NULL;
  WCHAR *iconW = iconPath[0] ? u8_to_w(iconPath) : NULL;
  WCHAR shortcutPathW[MAX_PATH];
  if (!desktopPath || !finalNameW || !targetW ||
      _snwprintf(shortcutPathW, MAX_PATH - 1, L"%ls\\%ls", desktopPathW,
                 finalNameW) < 0) {
    printf("Error: Failed to build shortcut path\n");
    free(desktopPath);
    free(finalNameW);
    free(targetW);
    free(workDirW);
    free(descW);
    free(iconW);
    g_cmd_rc = 1;
    return;
  }
  shortcutPathW[MAX_PATH - 1] = L'\0';
  char *shortcutPath = w_to_u8(shortcutPathW);

  // Create shortcut
  HRESULT hres = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
  if (FAILED(hres)) {
    printf("Error: Failed to initialize COM (hr=0x%08lX)\n", (unsigned long)hres);
    g_cmd_rc = 1;
    goto cleanup_shortcut;
  }

  {
    IShellLinkW *pShellLink = NULL;
    hres = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                            &IID_IShellLinkW, (LPVOID *)&pShellLink);
    if (FAILED(hres)) {
      printf("Error: Unable to create ShellLink object (hr=0x%08lX)\n",
             (unsigned long)hres);
      g_cmd_rc = 1;
    } else {
      // Set target path
      IShellLinkW_SetPath(pShellLink, targetW);

      // Set working directory
      if (workDirW) {
        IShellLinkW_SetWorkingDirectory(pShellLink, workDirW);
      } else {
        // Use target file directory as working directory
        WCHAR targetDir[MAX_PATH];
        wcsncpy(targetDir, targetW, MAX_PATH - 1);
        targetDir[MAX_PATH - 1] = L'\0';
        WCHAR *lastSlash = wcsrchr(targetDir, L'\\');
        if (lastSlash != NULL) {
          *lastSlash = L'\0';
          IShellLinkW_SetWorkingDirectory(pShellLink, targetDir);
        }
      }

      // Set description
      if (descW) {
        IShellLinkW_SetDescription(pShellLink, descW);
      }

      // Set icon
      IShellLinkW_SetIconLocation(pShellLink, iconW ? iconW : targetW, 0);

      // Save shortcut
      IPersistFile *pPersistFile = NULL;
      hres = IShellLinkW_QueryInterface(pShellLink, &IID_IPersistFile,
                                        (LPVOID *)&pPersistFile);
      if (SUCCEEDED(hres)) {
        hres = IPersistFile_Save(pPersistFile, shortcutPathW, TRUE);
        if (SUCCEEDED(hres)) {
          printf("Shortcut created: %s\n", shortcutPath ? shortcutPath : "?");
        } else {
          printf("Error: Unable to save shortcut to %s (hr=0x%08lX)\n",
                 shortcutPath ? shortcutPath : "?", (unsigned long)hres);
          g_cmd_rc = 1;
        }
        IPersistFile_Release(pPersistFile);
      } else {
        printf("Error: Unable to get IPersistFile interface (hr=0x%08lX)\n",
               (unsigned long)hres);
        g_cmd_rc = 1;
      }

      IShellLinkW_Release(pShellLink);
    }
    CoUninitialize();
  }

  // Refresh desktop to show the new shortcut icon
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);

cleanup_shortcut:
  free(desktopPath);
  free(finalNameW);
  free(targetW);
  free(workDirW);
  free(descW);
  free(iconW);
  free(shortcutPath);
}

// 检查启动目录中是否存在同名自启项
static BOOL autorun_entry_exists_w(const wchar_t *path) {
  DWORD attr = GetFileAttributesW(path);
  return (attr != INVALID_FILE_ATTRIBUTES) &&
         !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

void cmd_autorun(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd autorun --target=path [--name=name] [--args=args] [--workdir=dir] [--remove]\n");
      return;
    }
  }

  // Check required parameters
  char targetPath[MAX_PATH] = {0};
  char entryName[MAX_PATH] = {0};
  char arguments[MAX_PATH] = {0};
  char workingDir[MAX_PATH] = {0};
  BOOL removeEntry = FALSE;

  BOOL hasTarget = FALSE;

  // Parse parameters
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--target=", 9) == 0) {
      strncpy(targetPath, argv[i] + 9, MAX_PATH - 1);
      targetPath[MAX_PATH - 1] = '\0';
      hasTarget = TRUE;
    } else if (strncmp(argv[i], "--name=", 7) == 0) {
      strncpy(entryName, argv[i] + 7, MAX_PATH - 1);
      entryName[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--args=", 7) == 0) {
      strncpy(arguments, argv[i] + 7, MAX_PATH - 1);
      arguments[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--workdir=", 10) == 0) {
      strncpy(workingDir, argv[i] + 10, MAX_PATH - 1);
      workingDir[MAX_PATH - 1] = '\0';
    } else if (strcmp(argv[i], "--remove") == 0) {
      removeEntry = TRUE;
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // 创建需要 --target；移除允许仅用 --name（README 约定）
  if (removeEntry) {
    if (!hasTarget && entryName[0] == '\0') {
      printf("Error: --name or --target is required with --remove\n");
      g_cmd_rc = 1;
      return;
    }
  } else if (!hasTarget || targetPath[0] == '\0') {
    printf("Error: Target program path must be specified (--target=path)\n");
    g_cmd_rc = 1;
    return;
  }

  // If entry name is not specified, use target filename
  if (strlen(entryName) == 0) {
    char *fileName = strrchr(targetPath, '\\');
    if (fileName != NULL) {
      strncpy(entryName, fileName + 1, MAX_PATH - 1);
      entryName[MAX_PATH - 1] = '\0';
    } else {
      strncpy(entryName, targetPath, MAX_PATH - 1);
      entryName[MAX_PATH - 1] = '\0';
    }

    // Remove extension
    char *dot = strrchr(entryName, '.');
    if (dot != NULL) {
      *dot = '\0';
    }
  }

  if (!is_valid_entry_name(entryName)) {
    printf("Error: Invalid autorun entry name: %s\n", entryName);
    g_cmd_rc = 1;
    return;
  }

  // Add .lnk extension (avoid duplicating if caller already supplied it)
  char finalName[MAX_PATH];
  if (strlen(entryName) >= 4 &&
      _strnicmp(entryName + strlen(entryName) - 4, ".lnk", 4) == 0)
    snprintf(finalName, MAX_PATH, "%s", entryName);
  else
    snprintf(finalName, MAX_PATH, "%s.lnk", entryName);

  // 两边都检查：系统级与用户级开机自启目录（兼容XP/Vista/7/10/11）
  char systemStartupDir[MAX_PATH] = {0};
  char userStartupDir[MAX_PATH] = {0};
  BOOL hasSystemDir = GetStartupPath(TRUE, systemStartupDir, MAX_PATH);
  BOOL hasUserDir = GetStartupPath(FALSE, userStartupDir, MAX_PATH);

  if (!hasSystemDir && !hasUserDir) {
    printf("Error: Unable to get startup directory\n");
    g_cmd_rc = 1;
    return;
  }

  char systemShortcut[MAX_PATH] = {0};
  char userShortcut[MAX_PATH] = {0};
  if (hasSystemDir) {
    snprintf(systemShortcut, MAX_PATH, "%s\\%s", systemStartupDir, finalName);
  }
  if (hasUserDir) {
    snprintf(userShortcut, MAX_PATH, "%s\\%s", userStartupDir, finalName);
  }

  WCHAR *systemShortcutW = hasSystemDir ? u8_to_w(systemShortcut) : NULL;
  WCHAR *userShortcutW = hasUserDir ? u8_to_w(userShortcut) : NULL;
  if ((hasSystemDir && !systemShortcutW) || (hasUserDir && !userShortcutW)) {
    printf("Error: Failed to convert startup path to Unicode\n");
    free(systemShortcutW);
    free(userShortcutW);
    g_cmd_rc = 1;
    return;
  }

  BOOL systemExists =
      systemShortcutW && autorun_entry_exists_w(systemShortcutW);
  BOOL userExists = userShortcutW && autorun_entry_exists_w(userShortcutW);

  // 两边都存在同名项：去重，只保留系统级
  if (systemExists && userExists) {
    if (DeleteFileW(userShortcutW)) {
      printf("Duplicate autorun entry removed from user startup directory "
             "(keeping system entry): %s\n", entryName);
      userExists = FALSE;
    } else {
      printf("Warning: Unable to remove duplicate user autorun entry: %s "
             "(Error code: %lu)\n", userShortcut, GetLastError());
    }
  }

  if (removeEntry) {
    // Remove autorun entry from both startup directories if present
    BOOL removed = FALSE;
    DWORD lastError = ERROR_FILE_NOT_FOUND;

    if (systemExists) {
      if (DeleteFileW(systemShortcutW)) {
        printf("Autorun entry removed: %s\n", entryName);
        printf("From system startup directory\n");
        removed = TRUE;
      } else {
        lastError = GetLastError();
      }
    }
    if (userExists) {
      if (DeleteFileW(userShortcutW)) {
        printf("Autorun entry removed: %s\n", entryName);
        printf("From user startup directory\n");
        removed = TRUE;
      } else {
        lastError = GetLastError();
      }
    }

    // If still not removed, report error
    if (!removed) {
      if (lastError == ERROR_FILE_NOT_FOUND) {
        printf("Autorun entry not found: %s\n", entryName);
      } else {
        printf("Error: Unable to remove autorun entry: %s (Error code: %lu)\n",
               entryName, lastError);
      }
      g_cmd_rc = 1;
    }
  } else {
    // Add or update autorun entry (create shortcut)
    BOOL isAdmin = IsRunAsAdmin();

    // 非管理员无法写入系统级：若系统级已有同名项则保留系统级，
    // 不再在用户级创建重复项
    if (!isAdmin && systemExists) {
      printf("Autorun entry already exists in system startup directory, "
             "keeping system entry: %s\n", entryName);
      free(systemShortcutW);
      free(userShortcutW);
      return;
    }

    // 根据权限选择开机自启目录：管理员优先系统级
    BOOL useSystemStartup = FALSE;
    char shortcutPath[MAX_PATH] = {0};
    WCHAR *shortcutPathW = NULL;

    if (isAdmin && hasSystemDir) {
      useSystemStartup = TRUE;
      snprintf(shortcutPath, MAX_PATH, "%s", systemShortcut);
      shortcutPathW = systemShortcutW;
    } else {
      if (!hasUserDir) {
        printf("Error: Unable to get startup directory\n");
        free(systemShortcutW);
        free(userShortcutW);
        g_cmd_rc = 1;
        return;
      }
      snprintf(shortcutPath, MAX_PATH, "%s", userShortcut);
      shortcutPathW = userShortcutW;
    }

    WCHAR *targetW = u8_to_w(targetPath);
    WCHAR *argumentsW = arguments[0] ? u8_to_w(arguments) : NULL;
    WCHAR *workingDirW = workingDir[0] ? u8_to_w(workingDir) : NULL;
    if (!targetW || (arguments[0] && !argumentsW) ||
        (workingDir[0] && !workingDirW)) {
      printf("Error: Failed to convert arguments to Unicode\n");
      free(targetW);
      free(argumentsW);
      free(workingDirW);
      free(systemShortcutW);
      free(userShortcutW);
      g_cmd_rc = 1;
      return;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    IShellLinkW *pShellLink = NULL;
    HRESULT hres =
        CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                         &IID_IShellLinkW, (LPVOID *)&pShellLink);

    if (SUCCEEDED(hres)) {
      // Set target path
      IShellLinkW_SetPath(pShellLink, targetW);

      // Set working directory
      if (workingDirW) {
        IShellLinkW_SetWorkingDirectory(pShellLink, workingDirW);
      } else {
        // Use target file directory as working directory
        WCHAR targetDir[MAX_PATH];
        wcsncpy(targetDir, targetW, MAX_PATH - 1);
        targetDir[MAX_PATH - 1] = L'\0';
        WCHAR *lastSlash = wcsrchr(targetDir, L'\\');
        if (lastSlash != NULL) {
          *lastSlash = L'\0';
          IShellLinkW_SetWorkingDirectory(pShellLink, targetDir);
        }
      }

      // Set arguments
      if (argumentsW) {
        IShellLinkW_SetArguments(pShellLink, argumentsW);
      }

      // Save shortcut
      IPersistFile *pPersistFile = NULL;
      hres = IShellLinkW_QueryInterface(pShellLink, &IID_IPersistFile,
                                        (LPVOID *)&pPersistFile);

      if (SUCCEEDED(hres)) {
        hres = IPersistFile_Save(pPersistFile, shortcutPathW, TRUE);

        if (SUCCEEDED(hres)) {
          printf("Autorun entry added/updated: %s\n", entryName);
          printf("Shortcut created: %s\n", shortcutPath);
          if (useSystemStartup) {
            printf("In system startup directory\n");
            // 写入系统级后，删除用户级同名重复项，只保留系统级
            if (userExists && userShortcutW) {
              if (DeleteFileW(userShortcutW)) {
                printf("Duplicate autorun entry removed from user startup "
                       "directory (keeping system entry)\n");
                userExists = FALSE;
              } else {
                printf("Warning: Unable to remove duplicate user autorun "
                       "entry: %s (Error code: %lu)\n",
                       userShortcut, GetLastError());
              }
            }
          } else {
            printf("In user startup directory\n");
          }

          if (arguments[0]) {
            printf("Arguments: %s\n", arguments);
          }
        } else {
          // If failed to save to system startup directory, try user startup
          // directory
          if (useSystemStartup) {
            if (systemExists) {
              // 系统级已存在时不能用用户级覆盖，避免出现重复项
              printf("Error: Unable to update system autorun entry: %s\n",
                     shortcutPath);
              g_cmd_rc = 1;
            } else if (hasUserDir && userShortcutW) {
              printf("Unable to save to system startup directory, trying user "
                     "startup directory...\n");
              hres = IPersistFile_Save(pPersistFile, userShortcutW, TRUE);

              if (SUCCEEDED(hres)) {
                printf("Autorun entry added/updated: %s\n", entryName);
                printf("Shortcut created: %s\n", userShortcut);
                printf("In user startup directory\n");

                if (arguments[0]) {
                  printf("Arguments: %s\n", arguments);
                }
              } else {
                printf("Error: Unable to save shortcut to %s\n", userShortcut);
                g_cmd_rc = 1;
              }
            } else {
              printf("Error: Unable to save shortcut to %s\n", shortcutPath);
              g_cmd_rc = 1;
            }
          } else {
            printf("Error: Unable to save shortcut to %s\n", shortcutPath);
            g_cmd_rc = 1;
          }
        }

        IPersistFile_Release(pPersistFile);
      } else {
        printf("Error: Unable to get IPersistFile interface (hr=0x%08lX)\n",
               (unsigned long)hres);
        g_cmd_rc = 1;
      }

      IShellLinkW_Release(pShellLink);
    } else {
      printf("Error: Unable to create shortcut object (hr=0x%08lX)\n",
             (unsigned long)hres);
      g_cmd_rc = 1;
    }

    CoUninitialize();

    free(targetW);
    free(argumentsW);
    free(workingDirW);
  }

  free(systemShortcutW);
  free(userShortcutW);
}

void cmd_task(int argc, char *argv[]) {

  // L12修复：支持--h/--help（在提权逻辑之前，避免查看帮助触发UAC）
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd task --name=task_name --exec=program_path [--trigger=daily|weekly|monthly] [--starttime=HH:MM] [--startdate=YYYY-MM-DD] [--remove]\n");
      return;
    }
  }

  // Parse parameters
  char taskName[MAX_PATH] = {0};
  char programPath[MAX_PATH] = {0};
  char triggerType[20] = "daily"; // default trigger
  char startTime[10] = "09:00";   // default start time
  char startDate[15] = {0};       // default to today
  BOOL removeTask = FALSE;

  BOOL hasName = FALSE;
  BOOL hasExec = FALSE;

  // Get current date as default start date
  SYSTEMTIME st;
  GetLocalTime(&st);
  snprintf(startDate, sizeof(startDate), "%04d-%02d-%02d", st.wYear, st.wMonth,
           st.wDay);

  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--name=", 7) == 0) {
      strncpy(taskName, argv[i] + 7, MAX_PATH - 1);
      taskName[MAX_PATH - 1] = '\0';
      hasName = TRUE;
    } else if (strncmp(argv[i], "--exec=", 7) == 0) {
      strncpy(programPath, argv[i] + 7, MAX_PATH - 1);
      programPath[MAX_PATH - 1] = '\0';
      hasExec = TRUE;
    } else if (strncmp(argv[i], "--trigger=", 10) == 0) {
      strncpy(triggerType, argv[i] + 10, sizeof(triggerType) - 1);
      triggerType[sizeof(triggerType) - 1] = '\0';
    } else if (strncmp(argv[i], "--starttime=", 12) == 0) {
      strncpy(startTime, argv[i] + 12, sizeof(startTime) - 1);
      startTime[sizeof(startTime) - 1] = '\0';
    } else if (strncmp(argv[i], "--startdate=", 12) == 0) {
      strncpy(startDate, argv[i] + 12, sizeof(startDate) - 1);
      startDate[sizeof(startDate) - 1] = '\0';
    } else if (strcmp(argv[i], "--remove") == 0) {
      removeTask = TRUE;
    } else if (strcmp(argv[i], "--once") == 0) {
      // 提权标记，由 ElevatePrivileges 追加
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // Check required parameters
  if (!hasName) {
    printf("Error: Task name must be specified (--name=task_name)\n");
    g_cmd_rc = 1;
    return;
  }
  if (!removeTask && !hasExec) {
    printf("Error: Program path must be specified (--exec=program_path)\n");
    g_cmd_rc = 1;
    return;
  }

  // H1修复：校验将嵌入schtasks命令的参数，拒绝命令注入危险字符与非法格式
  if (contains_cmd_metachar(taskName) || contains_cmd_metachar(programPath)) {
    printf("Error: Invalid characters in --name or --exec (quote, percent, ampersand, pipe, redirect and control characters are not allowed)\n");
    g_cmd_rc = 1;
    return;
  }
  // 白名单校验 trigger 类型，防止经 --trigger 注入 schtasks 命令
  if (!removeTask && strcmp(triggerType, "daily") != 0 &&
      strcmp(triggerType, "weekly") != 0 &&
      strcmp(triggerType, "monthly") != 0) {
    printf("Error: Invalid --trigger, expected daily|weekly|monthly\n");
    g_cmd_rc = 1;
    return;
  }
  if (!removeTask && !is_valid_hhmm(startTime)) {
    printf("Error: Invalid --starttime, expected HH:MM format (e.g. 09:00)\n");
    g_cmd_rc = 1;
    return;
  }
  if (!removeTask && !is_valid_yyyymmdd(startDate)) {
    printf("Error: Invalid --startdate, expected YYYY-MM-DD format (e.g. 2026-01-01)\n");
    g_cmd_rc = 1;
    return;
  }

  // 尝试创建/删除任务通常需要管理员权限
  BOOL needAdmin = TRUE;

  // 检查是否已经尝试过提权（防止无限循环）
  BOOL alreadyElevated = FALSE;
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--once") == 0) {
      alreadyElevated = TRUE;
      break;
    }
  }

  // 如果需要管理员权限但当前没有管理员权限，则尝试提升权限
  if (needAdmin && !IsRunAsAdmin() && !alreadyElevated) {
    printf("创建/删除计划任务需要管理员权限，正在请求权限提升...\n");

    // 尝试提升权限
    if (ElevatePrivileges(argc, argv)) {
      // 如果提升成功，程序会以管理员权限重新运行，当前进程会退出
      return;
    } else {
      // 如果提升失败，询问用户是否继续以普通权限尝试
      printf("权限提升失败，将以普通权限尝试...\n");
    }
  }

  if (removeTask) {
    printf("Deleting scheduled task: %s\n", taskName);
    char command[1024];
    snprintf(command, sizeof(command), "schtasks /delete /tn \"%s\" /f",
             taskName);

    printf("Executing command: %s\n", command);

    int result;
    {
      int wlen = MultiByteToWideChar(CP_UTF8, 0, command, -1, NULL, 0);
      if (wlen <= 0) {
        printf("Error: Failed to convert command to Unicode\n");
        g_cmd_rc = 1;
        return;
      }
      wchar_t *wcommand = (wchar_t *)malloc(wlen * sizeof(wchar_t));
      if (!wcommand) {
        printf("Error: Memory allocation failed\n");
        g_cmd_rc = 1;
        return;
      }
      MultiByteToWideChar(CP_UTF8, 0, command, -1, wcommand, wlen);
      result = _wsystem(wcommand);
      free(wcommand);
    }
    if (result == 0) {
      printf("Task '%s' removed successfully\n", taskName);
    } else {
      printf("Error: Failed to remove task '%s'\n", taskName);
      g_cmd_rc = 1;
    }
    return;
  }

  printf("Creating scheduled task: %s\n", taskName);
  printf("Program: %s\n", programPath);
  printf("Trigger: %s\n", triggerType);
  printf("Start time: %s\n", startTime);
  printf("Start date: %s\n", startDate);

  // 检查Windows版本以确定使用哪种方法
  DWORD dwMajorVersion = 0, dwMinorVersion = 0;
  GetWindowsVersionSafe(&dwMajorVersion, &dwMinorVersion);

  BOOL isWindowsXP = (dwMajorVersion == 5 &&
                      dwMinorVersion == 1); // Windows XP是5.1版本

  char command[1024];

  if (isWindowsXP) {
    // Windows XP兼容实现
    printf("Using Windows XP compatible mode\n");
    char scheduleType[20];

    // 确定调度类型
    if (strcmp(triggerType, "weekly") == 0) {
      strncpy(scheduleType, "WEEKLY", sizeof(scheduleType) - 1);
    } else if (strcmp(triggerType, "monthly") == 0) {
      strncpy(scheduleType, "MONTHLY", sizeof(scheduleType) - 1);
    } else { // 每日任务
      strncpy(scheduleType, "DAILY", sizeof(scheduleType) - 1);
    }
    scheduleType[sizeof(scheduleType) - 1] = '\0';

    // 构建schtasks命令 - XP兼容模式，不使用/sd参数
    snprintf(command, sizeof(command),
             "schtasks /create /tn \"%s\" /tr \"%s\" /sc %s /st %s", taskName,
             programPath, scheduleType, startTime);
  } else {
    // 新版本Windows实现，支持更多参数
    printf("Using modern Windows mode\n");
    char scheduleType[20];

    // 确定调度类型
    if (strcmp(triggerType, "weekly") == 0) {
      strncpy(scheduleType, "WEEKLY", sizeof(scheduleType) - 1);
    } else if (strcmp(triggerType, "monthly") == 0) {
      strncpy(scheduleType, "MONTHLY", sizeof(scheduleType) - 1);
    } else { // 每日任务
      strncpy(scheduleType, "DAILY", sizeof(scheduleType) - 1);
    }
    scheduleType[sizeof(scheduleType) - 1] = '\0';

    // 构建schtasks命令 - 现代模式，包含开始日期
    snprintf(command, sizeof(command),
             "schtasks /create /tn \"%s\" /tr \"%s\" /sc %s /st %s /sd %s",
             taskName, programPath, scheduleType, startTime, startDate);
  }

  printf("Executing command: %s\n", command);

  // H1修复：参数已通过白名单校验，注入风险已消除
  // H4修复：命令行参数为UTF-8编码，转换为宽字符后用_wsystem执行，
  //         避免GBK控制台下中文任务名/路径乱码
  int result;
  {
    int wlen = MultiByteToWideChar(CP_UTF8, 0, command, -1, NULL, 0);
    if (wlen <= 0) {
      printf("Error: Failed to convert command to Unicode\n");
      g_cmd_rc = 1;
      return;
    }
    wchar_t *wcommand = (wchar_t *)malloc(wlen * sizeof(wchar_t));
    if (!wcommand) {
      printf("Error: Memory allocation failed\n");
      g_cmd_rc = 1;
      return;
    }
    MultiByteToWideChar(CP_UTF8, 0, command, -1, wcommand, wlen);
    result = _wsystem(wcommand);
    free(wcommand);
  }
  if (result == 0) {
    printf("Task '%s' created successfully\n", taskName);
  } else {
    printf("Error: Failed to create task '%s'\n", taskName);
    g_cmd_rc = 1;
  }
}

void cmd_restart(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd restart --path=process_path [--workdir=working_directory]\n");
      return;
    }
  }

  // Parse parameters
  char processPath[MAX_PATH] = {0};
  char workingDir[MAX_PATH] = {0};
  BOOL hasPath = FALSE;
  BOOL hasWorkDir = FALSE;

  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--path=", 7) == 0) {
      strncpy(processPath, argv[i] + 7, MAX_PATH - 1);
      processPath[MAX_PATH - 1] = '\0';
      hasPath = TRUE;
    } else if (strncmp(argv[i], "--workdir=", 10) == 0) {
      strncpy(workingDir, argv[i] + 10, MAX_PATH - 1);
      workingDir[MAX_PATH - 1] = '\0';
      hasWorkDir = TRUE;
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // Check required parameters
  if (!hasPath || processPath[0] == '\0') {
    printf("Error: Process path must be specified (--path=process_path)\n");
    g_cmd_rc = 1;
    return;
  }

  WCHAR *processPathW = u8_to_w(processPath);
  WCHAR *workingDirW = hasWorkDir && workingDir[0] ? u8_to_w(workingDir) : NULL;
  if (!processPathW || (hasWorkDir && workingDir[0] && !workingDirW)) {
    printf("Error: Failed to convert path to Unicode\n");
    free(processPathW);
    free(workingDirW);
    g_cmd_rc = 1;
    return;
  }

  // Check if file exists
  if (GetFileAttributesW(processPathW) == INVALID_FILE_ATTRIBUTES) {
    printf("Error: Process file does not exist: %s\n", processPath);
    free(processPathW);
    free(workingDirW);
    g_cmd_rc = 1;
    return;
  }

  // Check if working directory exists (if specified)
  if (workingDirW &&
      GetFileAttributesW(workingDirW) == INVALID_FILE_ATTRIBUTES) {
    printf("Warning: Working directory does not exist: %s\n", workingDir);
    hasWorkDir = FALSE; // Don't use invalid working directory
    free(workingDirW);
    workingDirW = NULL;
  }

  printf("Restarting process: %s\n", processPath);

  // Get filename from path
  const WCHAR *fileNameW = wcsrchr(processPathW, L'\\');
  fileNameW = fileNameW ? fileNameW + 1 : processPathW;

  // Remove extension for process name comparison
  WCHAR processName[MAX_PATH];
  wcsncpy(processName, fileNameW, MAX_PATH - 1);
  processName[MAX_PATH - 1] = L'\0';
  WCHAR *dot = wcsrchr(processName, L'.');
  if (dot != NULL) {
    *dot = L'\0';
  }

  // First, try to find and kill existing processes with the same name
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        WCHAR procName[MAX_PATH];
        wcsncpy(procName, pe32.szExeFile, MAX_PATH - 1);
        procName[MAX_PATH - 1] = L'\0';

        WCHAR *procDot = wcsrchr(procName, L'.');
        if (procDot != NULL) {
          *procDot = L'\0';
        }

        if (_wcsicmp(procName, processName) == 0) {
          // Found matching process, kill it
          HANDLE hProcess =
              OpenProcess(PROCESS_TERMINATE, FALSE, pe32.th32ProcessID);
          if (hProcess != NULL) {
            if (TerminateProcess(hProcess, 0)) {
              char *nameUtf8 = w_to_u8(pe32.szExeFile);
              printf("Killed process: %s (PID: %lu)\n",
                     nameUtf8 ? nameUtf8 : "?", pe32.th32ProcessID);
              free(nameUtf8);
            } else {
              char *nameUtf8 = w_to_u8(pe32.szExeFile);
              printf("Failed to kill process: %s (PID: %lu)\n",
                     nameUtf8 ? nameUtf8 : "?", pe32.th32ProcessID);
              free(nameUtf8);
            }
            CloseHandle(hProcess);
          } else {
            char *nameUtf8 = w_to_u8(pe32.szExeFile);
            printf("Failed to open process: %s (PID: %lu)\n",
                   nameUtf8 ? nameUtf8 : "?", pe32.th32ProcessID);
            free(nameUtf8);
          }
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  }

  // Wait for processes to terminate with a timeout
  BOOL processStillRunning = TRUE;
  DWORD waitCount = 0;
  const DWORD maxWaitCount = 10; // 最多等待5秒

  while (processStillRunning && waitCount < maxWaitCount) {
    Sleep(500); // 每次等待500毫秒
    waitCount++;

    processStillRunning = FALSE;
    HANDLE hSnapshot2 = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot2 != INVALID_HANDLE_VALUE) {
      PROCESSENTRY32W pe32_2;
      pe32_2.dwSize = sizeof(PROCESSENTRY32W);

      if (Process32FirstW(hSnapshot2, &pe32_2)) {
        do {
          WCHAR procName2[MAX_PATH];
          wcsncpy(procName2, pe32_2.szExeFile, MAX_PATH - 1);
          procName2[MAX_PATH - 1] = L'\0';

          WCHAR *procDot2 = wcsrchr(procName2, L'.');
          if (procDot2 != NULL) {
            *procDot2 = L'\0';
          }

          if (_wcsicmp(procName2, processName) == 0) {
            processStillRunning = TRUE;
            printf("Process still running, waiting... (%lu/%lu)\n", waitCount,
                   maxWaitCount);
            break;
          }
        } while (Process32NextW(hSnapshot2, &pe32_2));
      }
      CloseHandle(hSnapshot2);
    }
  }

  if (processStillRunning) {
    printf("Warning: Some processes may still be running after timeout\n");
  } else {
    printf("All processes terminated successfully\n");
  }

  // Now start the new process
  STARTUPINFOW si = {0};
  PROCESS_INFORMATION pi = {0};
  si.cb = sizeof(si);

  // 如果没有指定工作目录，则使用进程所在目录作为工作目录
  WCHAR *effectiveWorkDir = NULL;
  WCHAR processDir[MAX_PATH] = {0};

  if (hasWorkDir && workingDirW) {
    effectiveWorkDir = workingDirW;
  }

  // 如果没有有效的工作目录，使用进程所在目录
  if (effectiveWorkDir == NULL) {
    wcsncpy(processDir, processPathW, MAX_PATH - 1);
    processDir[MAX_PATH - 1] = L'\0';
    WCHAR *lastSlash = wcsrchr(processDir, L'\\');
    if (lastSlash != NULL) {
      *lastSlash = L'\0';
      // 检查进程目录是否存在
      if (GetFileAttributesW(processDir) != INVALID_FILE_ATTRIBUTES) {
        effectiveWorkDir = processDir;
      }
    }
  }

  // 如果仍然没有有效的工作目录，CreateProcessW将使用默认工作目录
  if (effectiveWorkDir == NULL) {
    printf("Warning: No valid working directory found, using system default\n");
  }

  // 构造带引号的命令行，避免路径含空格时 CreateProcess 解析失败
  WCHAR cmdLine[MAX_PATH * 2];
  if (_snwprintf(cmdLine, MAX_PATH * 2 - 1, L"\"%ls\"", processPathW) < 0) {
    printf("Error: Command line too long\n");
    free(processPathW);
    free(workingDirW);
    g_cmd_rc = 1;
    return;
  }
  cmdLine[MAX_PATH * 2 - 1] = L'\0';

  // Create the process
  if (CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL,
                     effectiveWorkDir, &si, &pi)) {
    printf("Started process: %s (PID: %lu)\n", processPath, pi.dwProcessId);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
  } else {
    printf("Failed to start process: %s\n", processPath);
    printf("Error code: %lu\n", GetLastError());
    g_cmd_rc = 1;
  }

  free(processPathW);
  free(workingDirW);
}

//==============================================================================
// kill_restart: 等旧进程退出 -> 切换 app 目录 -> 启动新进程 -> 清理
// 用于 pyd 编译部署后的外部更新切换（替代 utils 的 update_updater.vbs）
//==============================================================================
#define KR_MAX_PATH 1024

typedef struct {
  DWORD pid;
  char exe_path_utf8[KR_MAX_PATH];
  char app_dir_utf8[KR_MAX_PATH];
  char staging_dir_utf8[KR_MAX_PATH];
  char tmp_dir_utf8[KR_MAX_PATH];
  char work_dir_utf8[KR_MAX_PATH];
  wchar_t exe_path[KR_MAX_PATH];
  wchar_t app_dir[KR_MAX_PATH];
  wchar_t staging_dir[KR_MAX_PATH];
  wchar_t tmp_dir[KR_MAX_PATH];
  wchar_t work_dir[KR_MAX_PATH];
  BOOL has_tmp_dir;
  BOOL has_work_dir;
  int wait_timeout;
  BOOL no_restart;
} KillRestartParams;

// 获取进程映像路径：Vista+ 优先 QueryFullProcessImageNameW(跨 WOW64 也可靠)，
// 失败/XP 回退 GetModuleFileNameExW(psapi)
typedef BOOL(WINAPI *KrQueryFullProcessImageNameW)(HANDLE, DWORD, LPWSTR,
                                                   PDWORD);
static BOOL kr_get_process_image_path(HANDLE hProc, WCHAR *buf,
                                      DWORD buf_count) {
  HMODULE hKernel;
  if (!hProc || !buf || buf_count == 0) {
    return FALSE;
  }
  hKernel = GetModuleHandleW(L"kernel32.dll");
  if (hKernel) {
    KrQueryFullProcessImageNameW pQuery =
        (KrQueryFullProcessImageNameW)GetProcAddress(
            hKernel, "QueryFullProcessImageNameW");
    if (pQuery) {
      DWORD sz = buf_count;
      if (pQuery(hProc, 0, buf, &sz) && sz > 0 && sz < buf_count) {
        buf[sz] = L'\0';
        return TRUE;
      }
    }
  }
  DWORD len = GetModuleFileNameExW(hProc, NULL, buf, buf_count);
  if (len > 0 && len < buf_count) {
    buf[len] = L'\0';
    return TRUE;
  }
  return FALSE;
}

static BOOL kr_utf8_to_wide(const char *src, wchar_t *dst, int dst_count) {
  if (!src || !dst || dst_count <= 0) {
    return FALSE;
  }
  return MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, dst_count) > 0;
}

static char *kr_wide_to_utf8(const wchar_t *src) {
  if (!src) {
    return NULL;
  }
  int n = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);
  if (n <= 0) {
    return NULL;
  }
  char *out = (char *)malloc((size_t)n);
  if (!out) {
    return NULL;
  }
  WideCharToMultiByte(CP_UTF8, 0, src, -1, out, n, NULL, NULL);
  return out;
}

static BOOL kr_copy_arg(char *dst, size_t dst_size, const char *val) {
  if (!dst || dst_size == 0 || !val) {
    return FALSE;
  }
  size_t len = strlen(val);
  if (len >= dst_size) {
    return FALSE;
  }
  memcpy(dst, val, len + 1);
  return TRUE;
}

// 严格解析正整数（拒绝负号/非数字/0/超范围）
static BOOL kr_parse_positive_dword(const char *s, DWORD *out) {
  if (!s || !*s || !out) {
    return FALSE;
  }
  for (const char *p = s; *p; p++) {
    if (*p < '0' || *p > '9') {
      return FALSE;
    }
  }
  errno = 0;
  char *end = NULL;
  unsigned long v = strtoul(s, &end, 10);
  if (errno != 0 || end == s || *end != '\0' || v == 0) {
    return FALSE;
  }
  *out = (DWORD)v;
  return TRUE;
}

// level: 0=info, 1=warning, 2=error；日志文件 UTF-8 追加，stdout 输出关键结果
static void kr_log(HANDLE hLog, int level, const char *fmt, ...) {
  char msg[2048];
  va_list ap;
  // 旧版 msvcrt 的 vsnprintf 截断时不补 '\0'，整块清零避免读取未初始化栈数据
  memset(msg, 0, sizeof(msg));
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg) - 1, fmt, ap);
  va_end(ap);

  if (level == 2) {
    printf("Error: %s\n", msg);
  } else if (level == 1) {
    printf("Warning: %s\n", msg);
  } else {
    printf("%s\n", msg);
  }
  fflush(stdout);

  if (hLog != INVALID_HANDLE_VALUE) {
    SYSTEMTIME st;
    char line[2304];
    memset(line, 0, sizeof(line));
    GetLocalTime(&st);
    const char *tag = (level == 2) ? " ERROR: " : (level == 1 ? " WARNING: " : " ");
    int n = snprintf(line, sizeof(line) - 1,
                     "%04u-%02u-%02u %02u:%02u:%02u [kill_restart]%s%s\r\n",
                     st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute,
                     st.wSecond, tag, msg);
    if (n > 0) {
      size_t wlen = strnlen(line, sizeof(line) - 1);
      DWORD written = 0;
      WriteFile(hLog, line, (DWORD)wlen, &written, NULL);
    }
  }
}

// 递归创建目录（逐级 CreateDirectoryW，已存在不报错）
static void kr_mkdirs_wide(const wchar_t *dir) {
  wchar_t tmp[KR_MAX_PATH];
  size_t len;
  if (!dir) {
    return;
  }
  len = wcslen(dir);
  if (len == 0 || len >= KR_MAX_PATH) {
    return;
  }
  wcscpy(tmp, dir);
  for (size_t i = 0; i < len; i++) {
    if (tmp[i] == L'\\' || tmp[i] == L'/') {
      if (i == 0) {
        continue;
      }
      if (i == 2 && tmp[1] == L':') {
        continue; // 跳过 "C:\"
      }
      wchar_t saved = tmp[i];
      tmp[i] = L'\0';
      if (tmp[0] != L'\0') {
        CreateDirectoryW(tmp, NULL);
      }
      tmp[i] = saved;
    }
  }
  CreateDirectoryW(tmp, NULL);
}

static void kr_ensure_parent_dir_wide(const wchar_t *file_path) {
  wchar_t dir[KR_MAX_PATH];
  size_t len;
  if (!file_path) {
    return;
  }
  len = wcslen(file_path);
  if (len == 0 || len >= KR_MAX_PATH) {
    return;
  }
  wcscpy(dir, file_path);
  wchar_t *slash = wcsrchr(dir, L'\\');
  wchar_t *slash2 = wcsrchr(dir, L'/');
  if (slash2 && (!slash || slash2 > slash)) {
    slash = slash2;
  }
  if (!slash) {
    return;
  }
  if (slash == dir + 2 && dir[1] == L':') {
    return; // 盘根目录
  }
  *slash = L'\0';
  if (dir[0] != L'\0') {
    kr_mkdirs_wide(dir);
  }
}

// 规范化绝对路径并去掉末尾多余分隔符（保留 "C:\"）
static BOOL kr_normalize_wide_path(const wchar_t *in, wchar_t *out,
                                   DWORD out_count) {
  DWORD n;
  size_t len;
  if (!in || !out || out_count == 0) {
    return FALSE;
  }
  n = GetFullPathNameW(in, out_count, out, NULL);
  if (n == 0 || n >= out_count) {
    return FALSE;
  }
  len = wcslen(out);
  while (len > 1 && (out[len - 1] == L'\\' || out[len - 1] == L'/')) {
    if (len == 3 && out[1] == L':') {
      break;
    }
    out[--len] = L'\0';
  }
  return TRUE;
}

// 展开 8.3 短名(如 C:\PROGRA~1)；整条路径不存在时展开最长的已存在前缀，
// 再把剩余后缀拼回去。失败返回 FALSE，调用方保留原路径即可。
static BOOL kr_expand_short_path(const wchar_t *in, wchar_t *out, DWORD count) {
  DWORD n;
  size_t len;
  if (!in || !out || count == 0) {
    return FALSE;
  }
  n = GetLongPathNameW(in, out, count);
  if (n > 0 && n < count) {
    out[n] = L'\0';
    return TRUE;
  }
  len = wcslen(in);
  if (len == 0 || len >= KR_MAX_PATH) {
    return FALSE;
  }
  size_t cut = len;
  while (cut > 0) {
    size_t pos = cut;
    while (pos > 0 && in[pos - 1] != L'\\' && in[pos - 1] != L'/') {
      pos--;
    }
    if (pos == 0) {
      return FALSE; // 没有可缩短的路径分量
    }
    size_t prefix_len = pos - 1;
    if (prefix_len == 0 || prefix_len >= KR_MAX_PATH) {
      return FALSE;
    }
    wchar_t prefix[KR_MAX_PATH];
    wmemcpy(prefix, in, prefix_len);
    prefix[prefix_len] = L'\0';
    n = GetLongPathNameW(prefix, out, count);
    if (n > 0 && n < count) {
      size_t suffix_len = len - prefix_len;
      if ((size_t)n + suffix_len >= count) {
        return FALSE;
      }
      wmemcpy(out + n, in + prefix_len, suffix_len);
      out[n + suffix_len] = L'\0';
      return TRUE;
    }
    cut = prefix_len;
  }
  return FALSE;
}

// 规范化参数里的路径(转绝对路径 + 去尾随分隔符 + 去 \\?\ 前缀 + 展开 8.3 短名)，
// 统一使用规范化后的路径做校验和文件操作，避免尾随 "\" 拼出 "...\.old_xxx"
// 也避免用短名表示同一路径绕过重叠/安全校验
static BOOL kr_normalize_arg_wide(wchar_t *path, DWORD count) {
  wchar_t tmp[KR_MAX_PATH];
  const wchar_t *src = path;
  if (!path || count == 0) {
    return FALSE;
  }
  if (_wcsnicmp(src, L"\\\\?\\UNC\\", 8) == 0) {
    wchar_t unc[KR_MAX_PATH];
    if (_snwprintf(unc, KR_MAX_PATH - 1, L"\\\\%ls", src + 8) < 0) {
      return FALSE;
    }
    unc[KR_MAX_PATH - 1] = L'\0';
    if (!kr_normalize_wide_path(unc, tmp, KR_MAX_PATH)) {
      return FALSE;
    }
  } else if (wcsncmp(src, L"\\\\?\\", 4) == 0 && src[4] != L'\0' &&
             ((src[4] >= L'A' && src[4] <= L'Z') ||
              (src[4] >= L'a' && src[4] <= L'z')) &&
             src[5] == L':') {
    if (!kr_normalize_wide_path(src + 4, tmp, KR_MAX_PATH)) {
      return FALSE;
    }
  } else {
    if (!kr_normalize_wide_path(src, tmp, KR_MAX_PATH)) {
      return FALSE;
    }
  }
  wchar_t expanded[KR_MAX_PATH];
  if (kr_expand_short_path(tmp, expanded, KR_MAX_PATH)) {
    wcscpy(tmp, expanded);
  }
  // 拒绝未识别的设备命名空间(\\?\Volume{...}、\\.\、\??\ 等)：
  // 这类路径无法做可靠的重叠/盘根比较，且可能绕过安全校验
  if (wcsncmp(tmp, L"\\\\?\\", 4) == 0 ||
      wcsncmp(tmp, L"\\\\.\\", 4) == 0 ||
      wcsncmp(tmp, L"\\??\\", 4) == 0) {
    return FALSE;
  }
  if (wcslen(tmp) >= count) {
    return FALSE;
  }
  wcscpy(path, tmp);
  return TRUE;
}

// 查询路径状态: 1=存在(*out_attrs 为属性), 0=不存在, -1=访问错误/无法判断
static int kr_query_attrs(const wchar_t *path, DWORD *out_attrs) {
  DWORD a;
  if (!path) {
    return -1;
  }
  a = GetFileAttributesW(path);
  if (a != INVALID_FILE_ATTRIBUTES) {
    if (out_attrs) {
      *out_attrs = a;
    }
    return 1;
  }
  DWORD err = GetLastError();
  if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
    return 0;
  }
  return -1;
}

// 取 UNC 路径的卷前缀长度(\\server\share 结束位置，不含后续分隔符)
static size_t kr_unc_volume_prefix_len(const wchar_t *p) {
  size_t i;
  if (!p || p[0] != L'\\' || p[1] != L'\\') {
    return 0;
  }
  i = 2;
  while (p[i] && p[i] != L'\\') {
    i++;
  }
  if (p[i] != L'\\') {
    return 0; // 只有 server 没有 share
  }
  i++;
  while (p[i] && p[i] != L'\\') {
    i++;
  }
  return i; // 到 share 末尾(后面若是 '\' 或结尾都算同一卷)
}

// 两个规范化路径是否在同一卷(盘符或 UNC 共享前缀一致)
static BOOL kr_same_volume(const wchar_t *a, const wchar_t *b) {
  size_t alen, blen, i;
  if (!a || !b) {
    return FALSE;
  }
  if (a[0] == L'\\' && a[1] == L'\\') {
    // UNC: 比较 \\server\share 前缀(共享根与其子目录视为同卷)
    alen = kr_unc_volume_prefix_len(a);
    blen = kr_unc_volume_prefix_len(b);
    if (alen == 0 || blen == 0 || alen != blen) {
      return FALSE;
    }
    return _wcsnicmp(a, b, alen) == 0;
  }
  if (b[0] == L'\\' && b[1] == L'\\') {
    return FALSE;
  }
  if (a[1] != L':' || b[1] != L':') {
    return FALSE;
  }
  for (i = 0; i < 2; i++) {
    wchar_t ca = a[i], cb = b[i];
    if (ca >= L'a' && ca <= L'z') ca = (wchar_t)(ca - 32);
    if (cb >= L'a' && cb <= L'z') cb = (wchar_t)(cb - 32);
    if (ca != cb) {
      return FALSE;
    }
  }
  return TRUE;
}

// 是否盘根("C:\") 或 UNC 共享根("\\server\share")
static BOOL kr_is_root_wide(const wchar_t *path) {
  size_t len;
  if (!path) {
    return FALSE;
  }
  len = wcslen(path);
  if (len == 0) {
    return FALSE;
  }
  if (len == 1 && path[0] == L'\\') {
    return TRUE;
  }
  if (len == 2 && path[1] == L':' &&
      ((path[0] >= L'A' && path[0] <= L'Z') ||
       (path[0] >= L'a' && path[0] <= L'z'))) {
    return TRUE;
  }
  if (len == 3 && path[1] == L':' && path[2] == L'\\') {
    return TRUE;
  }
  // UNC: \\server\share 只有两段
  if (len > 2 && path[0] == L'\\' && path[1] == L'\\') {
    int parts = 0;
    for (size_t i = 2; i < len; i++) {
      if (path[i] == L'\\') {
        parts++;
      }
    }
    if (parts == 1 && path[len - 1] != L'\\') {
      return TRUE;
    }
  }
  return FALSE;
}

// 取长路径名(展开 8.3 短名)；失败时回退为规范化后的原路径
static BOOL kr_to_long_path(const wchar_t *in, wchar_t *out, DWORD count) {
  DWORD n;
  size_t len;
  if (!in || !out || count == 0) {
    return FALSE;
  }
  n = GetLongPathNameW(in, out, count);
  if (n == 0 || n >= count) {
    if (!kr_normalize_wide_path(in, out, count)) {
      return FALSE;
    }
  }
  len = wcslen(out);
  while (len > 1 && (out[len - 1] == L'\\' || out[len - 1] == L'/')) {
    if (len == 3 && out[1] == L':') {
      break;
    }
    out[--len] = L'\0';
  }
  return TRUE;
}

// 比较 --path 与进程映像路径是否同一个文件路径
// (全路径规范化 + 去 \\?\ 前缀 + 长路径展开 + 大小写不敏感)
static BOOL kr_same_image_path(const wchar_t *target_norm,
                               const wchar_t *image_raw) {
  wchar_t target_long[KR_MAX_PATH];
  wchar_t image_norm[KR_MAX_PATH];
  wchar_t image_long[KR_MAX_PATH];
  if (!kr_to_long_path(target_norm, target_long, KR_MAX_PATH)) {
    return FALSE;
  }
  // 映像路径可能带 \\?\ 前缀(QueryFullProcessImageNameW 对长路径/特殊进程返回)，
  // 先按参数口径规范化去掉前缀，再展开 8.3 短名后比较
  if (wcslen(image_raw) >= KR_MAX_PATH) {
    return FALSE;
  }
  wcscpy(image_norm, image_raw);
  if (!kr_normalize_arg_wide(image_norm, KR_MAX_PATH)) {
    return FALSE;
  }
  if (!kr_to_long_path(image_norm, image_long, KR_MAX_PATH)) {
    return FALSE;
  }
  return _wcsicmp(target_long, image_long) == 0;
}

// 以规范化 app 目录计算互斥锁名(不同安装目录互不阻塞, 同一 app 串行)
static void kr_mutex_name(const wchar_t *app_dir, wchar_t *out, size_t out_count) {
  unsigned int h = 2166136261u;
  for (const wchar_t *s = app_dir; *s; s++) {
    wchar_t c = *s;
    if (c >= L'A' && c <= L'Z') {
      c = (wchar_t)(c + 32);
    }
    h ^= (unsigned int)(c & 0xFFFF);
    h *= 16777619u;
  }
  _snwprintf(out, out_count - 1, L"Local\\spcmd_kill_restart_%08x", h);
  out[out_count - 1] = L'\0';
}

// 判断 parent 是否等于 child 或为其祖先目录（入参须已规范化）
static BOOL kr_is_same_or_ancestor(const wchar_t *parent,
                                   const wchar_t *child) {
  size_t plen = wcslen(parent);
  size_t clen = wcslen(child);
  if (plen == 0 || plen > clen) {
    return FALSE;
  }
  if (_wcsnicmp(parent, child, plen) != 0) {
    return FALSE;
  }
  if (plen == clen) {
    return TRUE;
  }
  if (child[plen] == L'\\' || child[plen] == L'/') {
    return TRUE;
  }
  return parent[plen - 1] == L'\\' || parent[plen - 1] == L'/';
}

// 递归删除目录（含只读属性文件）；路径不存在视为成功。
// 不跟随重解析点(junction/符号链接)：遇到只删除链接本身，不进入目标。
static BOOL kr_delete_tree_wide(const wchar_t *path) {
  DWORD attrs = 0;
  int q = kr_query_attrs(path, &attrs);
  if (q == 0) {
    return TRUE; // 本就不存在
  }
  if (q < 0) {
    return FALSE; // 访问被拒绝等: 不能当成功
  }
  if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) {
    // junction/符号链接目录: 只删链接本身(RemoveDirectory 不删除目标内容)
    // 不清除目标属性，避免影响链接指向的真实目录
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
      return RemoveDirectoryW(path) != 0;
    }
    return DeleteFileW(path) != 0;
  }
  if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    return DeleteFileW(path) != 0;
  }

  wchar_t pattern[KR_MAX_PATH];
  int n = _snwprintf(pattern, KR_MAX_PATH - 1, L"%ls\\*", path);
  if (n < 0 || n >= KR_MAX_PATH - 1) {
    SetLastError(ERROR_BUFFER_OVERFLOW);
    return FALSE;
  }
  pattern[KR_MAX_PATH - 1] = L'\0';

  WIN32_FIND_DATAW fd;
  HANDLE hFind = FindFirstFileW(pattern, &fd);
  BOOL ok = TRUE;
  DWORD firstErr = 0;
  if (hFind != INVALID_HANDLE_VALUE) {
    do {
      if (wcscmp(fd.cFileName, L".") == 0 ||
          wcscmp(fd.cFileName, L"..") == 0) {
        continue;
      }
      wchar_t child[KR_MAX_PATH];
      int cn = _snwprintf(child, KR_MAX_PATH - 1, L"%ls\\%ls", path,
                          fd.cFileName);
      if (cn < 0 || cn >= KR_MAX_PATH - 1) {
        if (firstErr == 0) {
          firstErr = ERROR_BUFFER_OVERFLOW;
        }
        ok = FALSE;
        continue;
      }
      child[KR_MAX_PATH - 1] = L'\0';
      if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        // 不进入 junction/符号链接目标，也不对链接调 SetFileAttributesW
        // (该 API 会跟随链接修改目标属性)，只删链接本身
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
          if (!RemoveDirectoryW(child)) {
            if (firstErr == 0) {
              firstErr = GetLastError();
            }
            ok = FALSE;
          }
        } else {
          if (!DeleteFileW(child)) {
            if (firstErr == 0) {
              firstErr = GetLastError();
            }
            ok = FALSE;
          }
        }
      } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if (!kr_delete_tree_wide(child)) {
          if (firstErr == 0) {
            firstErr = GetLastError();
          }
          ok = FALSE;
        }
      } else {
        SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(child)) {
          if (firstErr == 0) {
            firstErr = GetLastError();
          }
          ok = FALSE;
        }
      }
    } while (FindNextFileW(hFind, &fd));
    if (GetLastError() != ERROR_NO_MORE_FILES && firstErr == 0) {
      firstErr = GetLastError();
      ok = FALSE;
    }
    FindClose(hFind);
  } else if (GetLastError() != ERROR_FILE_NOT_FOUND) {
    firstErr = GetLastError();
    ok = FALSE;
  }
  if (ok) {
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    if (!RemoveDirectoryW(path)) {
      firstErr = GetLastError();
      ok = FALSE;
    }
  }
  if (!ok) {
    SetLastError(firstErr ? firstErr : ERROR_GEN_FAILURE);
  }
  return ok;
}

// 从 exe 完整路径提取所在目录
static void kr_get_parent_dir_wide(const wchar_t *file_path,
                                   wchar_t *out, int out_count) {
  size_t len = wcslen(file_path);
  if (len >= (size_t)out_count) {
    len = (size_t)out_count - 1;
  }
  wcsncpy(out, file_path, len);
  out[len] = L'\0';
  wchar_t *slash = wcsrchr(out, L'\\');
  wchar_t *slash2 = wcsrchr(out, L'/');
  if (slash2 && (!slash || slash2 > slash)) {
    slash = slash2;
  }
  if (!slash) {
    wcscpy(out, L".");
    return;
  }
  if (slash == out + 2 && out[1] == L':') {
    slash[1] = L'\0'; // 保留 "C:\"
  } else {
    *slash = L'\0';
  }
}

// 返回 0 成功 / 2 旧进程处理失败 / 3 旧目录改名失败 /
//      4 新目录顶上失败(已回滚) / 5 启动新进程失败(不回滚)
// 等待已打开句柄的旧进程退出，超时后强杀；返回 TRUE 表示进程已退出
static BOOL kr_wait_or_kill(HANDLE hOld, const KillRestartParams *p,
                            HANDLE hLog) {
  DWORD waited = 0;
  DWORD timeoutMs = (DWORD)p->wait_timeout * 1000u;
  BOOL exited = FALSE;
  while (waited < timeoutMs) {
    DWORD r = WaitForSingleObject(hOld, 500);
    if (r == WAIT_OBJECT_0) {
      exited = TRUE;
      break;
    }
    waited += 500;
  }
  if (!exited && WaitForSingleObject(hOld, 0) == WAIT_OBJECT_0) {
    exited = TRUE;
  }
  if (exited) {
    kr_log(hLog, 0, "old process (pid=%lu) exited", p->pid);
    return TRUE;
  }

  kr_log(hLog, 1, "old process (pid=%lu) still alive after %d s, terminating",
         p->pid, p->wait_timeout);
  if (!TerminateProcess(hOld, 0)) {
    DWORD err = GetLastError();
    kr_log(hLog, 1, "TerminateProcess failed (error=%lu)", err);
  }
  if (WaitForSingleObject(hOld, 3000) == WAIT_OBJECT_0) {
    kr_log(hLog, 0, "old process terminated");
    return TRUE;
  }
  kr_log(hLog, 2,
         "old process (pid=%lu) still alive after kill, abort (no swap)",
         p->pid);
  return FALSE;
}

static int kr_run(const KillRestartParams *p, HANDLE hLog) {
  kr_log(hLog, 0, "=== kill_restart start, pid=%lu, timeout=%d ===", p->pid,
         p->wait_timeout);

  // 1. 处理旧进程
  HANDLE hOld = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ |
                                PROCESS_TERMINATE | SYNCHRONIZE,
                            FALSE, p->pid);
  if (hOld == NULL) {
    DWORD err = GetLastError();
    if (err == ERROR_INVALID_PARAMETER) {
      kr_log(hLog, 0, "old process (pid=%lu) not found, treat as exited",
             p->pid);
    } else {
      kr_log(hLog, 2,
             "failed to open old process (pid=%lu, error=%lu), abort", p->pid,
             err);
      return 2;
    }
  } else if (WaitForSingleObject(hOld, 0) == WAIT_OBJECT_0) {
    // 进程句柄存在但进程已退出(PID 尚未被复用): 直接视为已退出
    kr_log(hLog, 0, "old process (pid=%lu) already exited", p->pid);
    CloseHandle(hOld);
  } else {
    // 校验映像路径，防止 PID 已被其它进程复用导致误杀
    WCHAR imagePath[KR_MAX_PATH];
    if (!kr_get_process_image_path(hOld, imagePath, KR_MAX_PATH)) {
      DWORD err = GetLastError();
      if (WaitForSingleObject(hOld, 0) == WAIT_OBJECT_0) {
        kr_log(hLog, 0, "old process (pid=%lu) already exited, treat as exited",
               p->pid);
        CloseHandle(hOld);
      } else {
        kr_log(hLog, 2,
               "failed to get image path of pid=%lu (error=%lu), abort", p->pid,
               err);
        CloseHandle(hOld);
        return 2;
      }
    } else {
      WCHAR normTarget[KR_MAX_PATH];
      WCHAR normImage[KR_MAX_PATH];
      if (!kr_normalize_wide_path(p->exe_path, normTarget, KR_MAX_PATH) ||
          !kr_normalize_wide_path(imagePath, normImage, KR_MAX_PATH)) {
        kr_log(hLog, 2, "failed to normalize process path, abort");
        CloseHandle(hOld);
        return 2;
      }

      if (!kr_same_image_path(normTarget, imagePath)) {
        char *imgUtf8 = kr_wide_to_utf8(normImage);
        kr_log(hLog, 0,
               "pid=%lu image path mismatch (%s), treat old process as exited",
               p->pid, imgUtf8 ? imgUtf8 : "?");
        free(imgUtf8);
        CloseHandle(hOld);
      } else {
        BOOL ok = kr_wait_or_kill(hOld, p, hLog);
        CloseHandle(hOld);
        if (!ok) {
          return 2;
        }
      }
    }
  }

  // 与 VBS 行为一致：等 1 秒让旧进程文件句柄/杀毒扫描释放
  Sleep(1000);

  // 2. 目录切换：app -> app.old_<时间戳>，staging -> app
  // 同一秒内已有同名 app.old_* 时(如上次启动失败残留)追加序号，避免 MoveFile 撞名失败
  WCHAR oldDir[KR_MAX_PATH];
  SYSTEMTIME now;
  GetLocalTime(&now);
  char *oldDirUtf8 = NULL;
  BOOL oldComposed = FALSE;
  for (int seq = 0; seq < 1000; seq++) {
    int n;
    if (seq == 0) {
      n = _snwprintf(oldDir, KR_MAX_PATH - 1,
                     L"%ls.old_%04u%02u%02u_%02u%02u%02u", p->app_dir,
                     now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
                     now.wSecond);
    } else {
      n = _snwprintf(oldDir, KR_MAX_PATH - 1,
                     L"%ls.old_%04u%02u%02u_%02u%02u%02u_%03d", p->app_dir,
                     now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
                     now.wSecond, seq);
    }
    if (n < 0 || n >= KR_MAX_PATH - 1) {
      break;
    }
    oldDir[KR_MAX_PATH - 1] = L'\0';
    oldComposed = TRUE;
    if (GetFileAttributesW(oldDir) == INVALID_FILE_ATTRIBUTES) {
      break;
    }
  }
  if (!oldComposed) {
    kr_log(hLog, 2, "old app dir path too long, abort");
    return 3;
  }

  DWORD appAttr = 0;
  int appQ = kr_query_attrs(p->app_dir, &appAttr);
  if (appQ < 0) {
    DWORD err = GetLastError();
    kr_log(hLog, 2, "cannot access old app dir (error=%lu): %s", err,
           p->app_dir_utf8);
    return 3;
  }
  BOOL movedOld = FALSE;
  if (appQ == 1) {
    if (!MoveFileW(p->app_dir, oldDir)) {
      DWORD err = GetLastError();
      kr_log(hLog, 2, "failed to move old app dir away (error=%lu): %s", err,
             p->app_dir_utf8);
      return 3;
    }
    movedOld = TRUE;
    oldDirUtf8 = kr_wide_to_utf8(oldDir);
    kr_log(hLog, 0, "old app dir moved to: %s",
           oldDirUtf8 ? oldDirUtf8 : "?");
    if (!MoveFileW(p->staging_dir, p->app_dir)) {
      DWORD err = GetLastError();
      kr_log(hLog, 2,
             "failed to move staging app dir in (error=%lu): %s", err,
             p->staging_dir_utf8);
      kr_log(hLog, 1, "rollback: restore old app dir");
      if (!MoveFileW(oldDir, p->app_dir)) {
        DWORD rerr = GetLastError();
        kr_log(hLog, 2,
               "rollback failed (error=%lu), old app dir kept at: %s", rerr,
               oldDirUtf8 ? oldDirUtf8 : "?");
      } else {
        kr_log(hLog, 0, "rollback ok, old app dir restored");
      }
      free(oldDirUtf8);
      return 4;
    }
  } else {
    kr_log(hLog, 1, "app dir not found, move staging dir in directly");
    if (!MoveFileW(p->staging_dir, p->app_dir)) {
      DWORD err = GetLastError();
      kr_log(hLog, 2,
             "failed to move staging app dir in (error=%lu): %s", err,
             p->staging_dir_utf8);
      return 4;
    }
  }
  kr_log(hLog, 0, "app dir swap success");

  // 3. 启动新进程（CreateProcessW 无参数，工作目录 --workdir 或 exe 所在目录）
  BOOL startedNew = FALSE;
  if (!p->no_restart) {
    WCHAR workDir[KR_MAX_PATH];
    BOOL useGiven = p->has_work_dir;
    if (useGiven) {
      DWORD wattr = GetFileAttributesW(p->work_dir);
      if (wattr == INVALID_FILE_ATTRIBUTES ||
          !(wattr & FILE_ATTRIBUTE_DIRECTORY)) {
        kr_log(hLog, 1, "workdir invalid, fallback to exe dir: %s",
               p->work_dir_utf8);
        useGiven = FALSE;
      }
    }
    if (useGiven) {
      wcsncpy(workDir, p->work_dir, KR_MAX_PATH - 1);
      workDir[KR_MAX_PATH - 1] = L'\0';
    } else {
      kr_get_parent_dir_wide(p->exe_path, workDir, KR_MAX_PATH);
    }

    WCHAR cmdLine[KR_MAX_PATH + 4];
    int cn = _snwprintf(cmdLine, KR_MAX_PATH + 3, L"\"%ls\"", p->exe_path);
    if (cn < 0 || cn >= KR_MAX_PATH + 3) {
      kr_log(hLog, 2, "command line too long");
      free(oldDirUtf8);
      return 5;
    }
    cmdLine[KR_MAX_PATH + 3] = L'\0';

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL, workDir,
                        &si, &pi)) {
      DWORD err = GetLastError();
      kr_log(hLog, 2, "failed to start new process (error=%lu): %s", err,
             p->exe_path_utf8);
      kr_log(hLog, 2,
             "app dir already switched to new version, no rollback");
      free(oldDirUtf8);
      return 5;
    }
    kr_log(hLog, 0, "new process started (pid=%lu)", pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    startedNew = TRUE;
  } else {
    kr_log(hLog, 0, "no-restart specified, skip starting new process");
  }

  // 4. 清理：启动新进程后延迟 1 秒再清理 app.old 与 --tmp-dir
  if (startedNew) {
    Sleep(1000);
  }
  if (movedOld) {
    if (kr_delete_tree_wide(oldDir)) {
      kr_log(hLog, 0, "old app dir cleaned: %s",
             oldDirUtf8 ? oldDirUtf8 : "?");
    } else {
      DWORD err = GetLastError();
      kr_log(hLog, 1, "failed to clean old app dir (error=%lu): %s", err,
             oldDirUtf8 ? oldDirUtf8 : "?");
    }
  }
  if (p->has_tmp_dir) {
    if (kr_delete_tree_wide(p->tmp_dir)) {
      kr_log(hLog, 0, "tmp dir cleaned: %s", p->tmp_dir_utf8);
    } else {
      DWORD err = GetLastError();
      kr_log(hLog, 1, "failed to clean tmp dir (error=%lu): %s", err,
             p->tmp_dir_utf8);
    }
  }
  free(oldDirUtf8);

  kr_log(hLog, 0, "=== kill_restart success ===");
  return 0;
}

// 参数/路径校验失败: 同时输出到 stdout 与日志(若已打开)，关闭日志句柄并返回 1
static int kr_cli_fail(HANDLE hLog, const char *fmt, ...) {
  char msg[2048];
  va_list ap;
  memset(msg, 0, sizeof(msg));
  va_start(ap, fmt);
  vsnprintf(msg, sizeof(msg) - 1, fmt, ap);
  va_end(ap);
  kr_log(hLog, 2, "%s", msg);
  if (hLog != INVALID_HANDLE_VALUE) {
    CloseHandle(hLog);
  }
  return 1;
}

int cmd_kill_restart(int argc, char *argv[]) {
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd kill_restart --pid=<pid> --path=<exe_path> "
             "--app-dir=<dir> --staging-dir=<dir> [--tmp-dir=<dir>] "
             "[--workdir=<dir>] [--log=<file>] [--wait-timeout=<seconds>] "
             "[--no-restart]\n");
      printf("Exit codes: 0 success, 1 invalid args, 2 old process failed, "
             "3 move old app dir failed, 4 move staging dir failed (rolled "
             "back), 5 start new process failed\n");
      return 0;
    }
  }

  KillRestartParams p;
  ZeroMemory(&p, sizeof(p));
  p.wait_timeout = 30;

  char pidStr[32] = {0};
  char timeoutStr[32] = {0};
  char logUtf8[KR_MAX_PATH] = {0};
  BOOL hasPid = FALSE;
  BOOL hasPath = FALSE;
  BOOL hasAppDir = FALSE;
  BOOL hasStaging = FALSE;
  BOOL hasLog = FALSE;
  BOOL hasTimeout = FALSE;
  BOOL timeoutTooLong = FALSE;
  HANDLE hLog = INVALID_HANDLE_VALUE;

  for (int i = 2; i < argc; i++) {
    const char *arg = argv[i];
    if (strncmp(arg, "--pid=", 6) == 0) {
      if (!kr_copy_arg(pidStr, sizeof(pidStr), arg + 6)) {
        printf("Error: --pid value too long\n");
        return 1;
      }
      hasPid = TRUE;
    } else if (strncmp(arg, "--path=", 7) == 0) {
      if (!kr_copy_arg(p.exe_path_utf8, sizeof(p.exe_path_utf8), arg + 7)) {
        printf("Error: --path value too long\n");
        return 1;
      }
      hasPath = TRUE;
    } else if (strncmp(arg, "--app-dir=", 10) == 0) {
      if (!kr_copy_arg(p.app_dir_utf8, sizeof(p.app_dir_utf8), arg + 10)) {
        printf("Error: --app-dir value too long\n");
        return 1;
      }
      hasAppDir = TRUE;
    } else if (strncmp(arg, "--staging-dir=", 14) == 0) {
      if (!kr_copy_arg(p.staging_dir_utf8, sizeof(p.staging_dir_utf8),
                       arg + 14)) {
        printf("Error: --staging-dir value too long\n");
        return 1;
      }
      hasStaging = TRUE;
    } else if (strncmp(arg, "--tmp-dir=", 10) == 0) {
      // 空值会被 GetFullPathNameW 解析成当前目录，可能在清理时误删整个 cwd
      if (arg[10] == '\0' ||
          !kr_copy_arg(p.tmp_dir_utf8, sizeof(p.tmp_dir_utf8), arg + 10)) {
        printf("Error: --tmp-dir must not be empty or too long\n");
        return 1;
      }
      p.has_tmp_dir = TRUE;
    } else if (strncmp(arg, "--workdir=", 10) == 0) {
      if (arg[10] == '\0' ||
          !kr_copy_arg(p.work_dir_utf8, sizeof(p.work_dir_utf8), arg + 10)) {
        printf("Error: --workdir must not be empty or too long\n");
        return 1;
      }
      p.has_work_dir = TRUE;
    } else if (strncmp(arg, "--log=", 6) == 0) {
      if (arg[6] == '\0' ||
          !kr_copy_arg(logUtf8, sizeof(logUtf8), arg + 6)) {
        printf("Error: --log must not be empty or too long\n");
        return 1;
      }
      hasLog = TRUE;
    } else if (strncmp(arg, "--wait-timeout=", 15) == 0) {
      hasTimeout = TRUE;
      // 空值/超长都视为非法，稍后统一告警并使用默认 30
      if (!kr_copy_arg(timeoutStr, sizeof(timeoutStr), arg + 15) ||
          arg[15] == '\0') {
        timeoutTooLong = TRUE;
        timeoutStr[0] = '\0';
      } else {
        timeoutTooLong = FALSE;
      }
    } else if (strcmp(arg, "--no-restart") == 0) {
      p.no_restart = TRUE;
    } else {
      // 显式全参数：未知参数直接报错，避免拼写错误被静默忽略(如 --no_restart 变成意外重启)
      printf("Error: unknown argument: %s\n", arg);
      return 1;
    }
  }

  // 参数校验
  if (!hasPid || !kr_parse_positive_dword(pidStr, &p.pid)) {
    printf("Error: valid --pid (<pid>) is required\n");
    return 1;
  }
  if (!hasPath || p.exe_path_utf8[0] == '\0') {
    printf("Error: --path is required\n");
    return 1;
  }
  if (!hasAppDir || p.app_dir_utf8[0] == '\0') {
    printf("Error: --app-dir is required\n");
    return 1;
  }
  if (!hasStaging || p.staging_dir_utf8[0] == '\0') {
    printf("Error: --staging-dir is required\n");
    return 1;
  }

  if (!kr_utf8_to_wide(p.exe_path_utf8, p.exe_path, KR_MAX_PATH) ||
      !kr_utf8_to_wide(p.app_dir_utf8, p.app_dir, KR_MAX_PATH) ||
      !kr_utf8_to_wide(p.staging_dir_utf8, p.staging_dir, KR_MAX_PATH)) {
    printf("Error: failed to convert path to Unicode\n");
    return 1;
  }
  if (p.has_tmp_dir &&
      !kr_utf8_to_wide(p.tmp_dir_utf8, p.tmp_dir, KR_MAX_PATH)) {
    printf("Error: failed to convert --tmp-dir to Unicode\n");
    return 1;
  }
  if (p.has_work_dir &&
      !kr_utf8_to_wide(p.work_dir_utf8, p.work_dir, KR_MAX_PATH)) {
    printf("Error: failed to convert --workdir to Unicode\n");
    return 1;
  }

  // 统一规范化为绝对路径(去尾随分隔符/展开相对路径/去 \\?\ 前缀)
  if (!kr_normalize_arg_wide(p.exe_path, KR_MAX_PATH) ||
      !kr_normalize_arg_wide(p.app_dir, KR_MAX_PATH) ||
      !kr_normalize_arg_wide(p.staging_dir, KR_MAX_PATH)) {
    printf("Error: failed to normalize path arguments\n");
    return 1;
  }
  if (p.has_tmp_dir && !kr_normalize_arg_wide(p.tmp_dir, KR_MAX_PATH)) {
    printf("Error: failed to normalize --tmp-dir\n");
    return 1;
  }
  if (p.has_work_dir && !kr_normalize_arg_wide(p.work_dir, KR_MAX_PATH)) {
    printf("Error: failed to normalize --workdir\n");
    return 1;
  }

  // 尽早打开日志文件：调用方通常以 DETACHED_PROCESS 启动，stdout 不可见，
  // 后续路径校验失败也必须能落到 update.log 里便于现场定位
  if (hasLog) {
    WCHAR logW[KR_MAX_PATH];
    if (!kr_utf8_to_wide(logUtf8, logW, KR_MAX_PATH) ||
        !kr_normalize_arg_wide(logW, KR_MAX_PATH)) {
      printf("Error: failed to convert/normalize --log path\n");
      return 1;
    }
    // 日志不能落在会被改名/删除的目录里(tmp/app/staging)，否则切换后日志丢失；
    // 也不能与目标 exe 同路径，避免覆盖可执行文件。
    if (_wcsicmp(logW, p.exe_path) == 0 ||
        kr_is_same_or_ancestor(p.app_dir, logW) ||
        kr_is_same_or_ancestor(p.staging_dir, logW) ||
        (p.has_tmp_dir && kr_is_same_or_ancestor(p.tmp_dir, logW))) {
      printf("Error: --log path conflicts with app/staging/tmp/exe: %s\n",
             logUtf8);
      return 1;
    }
    kr_ensure_parent_dir_wide(logW);
    hLog = CreateFileW(
        logW, FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hLog == INVALID_HANDLE_VALUE) {
      DWORD err = GetLastError();
      printf("Error: failed to open log file (error=%lu): %s\n", err, logUtf8);
      return 1;
    }
  }

  // --wait-timeout 非法(空/非数字/超范围/过长)告警并按默认 30
  if (hasTimeout) {
    DWORD timeoutVal = 0;
    if (timeoutTooLong || !kr_parse_positive_dword(timeoutStr, &timeoutVal) ||
        timeoutVal < 1 || timeoutVal > 3600) {
      kr_log(hLog, 1, "invalid --wait-timeout '%s', using default 30",
             timeoutTooLong ? "<empty or too long>" : timeoutStr);
      p.wait_timeout = 30;
    } else {
      p.wait_timeout = (int)timeoutVal;
    }
  }

  if (wcslen(p.app_dir) + 32 >= KR_MAX_PATH) {
    return kr_cli_fail(hLog, "--app-dir path too long");
  }

  // --path 必须是存在的普通文件
  DWORD attr = 0;
  int qres = kr_query_attrs(p.exe_path, &attr);
  if (qres != 1) {
    if (qres < 0) {
      return kr_cli_fail(hLog, "cannot access --path file: %s",
                          p.exe_path_utf8);
    }
    return kr_cli_fail(hLog, "Process file does not exist: %s",
                        p.exe_path_utf8);
  }
  if (attr & FILE_ATTRIBUTE_DIRECTORY) {
    return kr_cli_fail(hLog, "--path is a directory, not a file: %s",
                        p.exe_path_utf8);
  }

  // --staging-dir 必须存在且是目录
  qres = kr_query_attrs(p.staging_dir, &attr);
  if (qres != 1) {
    if (qres < 0) {
      return kr_cli_fail(hLog, "cannot access --staging-dir: %s",
                          p.staging_dir_utf8);
    }
    return kr_cli_fail(hLog, "staging dir does not exist: %s",
                        p.staging_dir_utf8);
  }
  if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
    return kr_cli_fail(hLog, "--staging-dir is not a directory: %s",
                        p.staging_dir_utf8);
  }

  // --app-dir 允许不存在，但存在时必须是目录，访问失败要明确报错
  qres = kr_query_attrs(p.app_dir, &attr);
  if (qres < 0) {
    return kr_cli_fail(hLog, "cannot access --app-dir: %s", p.app_dir_utf8);
  }
  if (qres == 1 && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
    return kr_cli_fail(hLog, "--app-dir exists but is not a directory: %s",
                        p.app_dir_utf8);
  }

  // ===== 防呆：路径重叠/同卷/重解析点 校验 =====
  // app-dir 不能是盘根/UNC共享根；不能包含 --path(exe 在 app 内会被改名挪走)
  if (kr_is_root_wide(p.app_dir)) {
    return kr_cli_fail(hLog, "--app-dir must not be a drive/UNC root: %s",
                        p.app_dir_utf8);
  }
  if (kr_is_same_or_ancestor(p.app_dir, p.exe_path) ||
      kr_is_same_or_ancestor(p.staging_dir, p.exe_path)) {
    return kr_cli_fail(hLog,
                        "--path must not be inside --app-dir/--staging-dir: %s",
                        p.exe_path_utf8);
  }
  // staging 与 app 不能重叠(相等或互为祖先)
  if (kr_is_same_or_ancestor(p.staging_dir, p.app_dir) ||
      kr_is_same_or_ancestor(p.app_dir, p.staging_dir)) {
    return kr_cli_fail(hLog, "--staging-dir overlaps with --app-dir: %s",
                        p.staging_dir_utf8);
  }
  // staging 与 app 必须在同一卷(跨卷 MoveFile 会失败)
  if (!kr_same_volume(p.staging_dir, p.app_dir)) {
    return kr_cli_fail(
        hLog, "--staging-dir and --app-dir must be on the same volume");
  }

  if (p.has_tmp_dir) {
    qres = kr_query_attrs(p.tmp_dir, &attr);
    if (qres < 0) {
      return kr_cli_fail(hLog, "cannot access --tmp-dir: %s",
                          p.tmp_dir_utf8);
    }
    if (qres == 1 && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
      return kr_cli_fail(hLog, "--tmp-dir exists but is not a directory: %s",
                          p.tmp_dir_utf8);
    }
    // 防误删：tmp-dir 不能是盘根/UNC共享根，不能等于/包含 app-dir 或 exe，
    // 也不能位于 app-dir 内。
    // 注意：允许 tmp-dir 等于/包含 staging-dir——生产布局就是 bak/tmp 下放 bak/tmp/app，
    // 切换时 staging 已改名移出 tmp，之后清理 tmp 不会影响新 app。
    if (kr_is_root_wide(p.tmp_dir) ||
        kr_is_same_or_ancestor(p.tmp_dir, p.app_dir) ||
        kr_is_same_or_ancestor(p.tmp_dir, p.exe_path) ||
        kr_is_same_or_ancestor(p.app_dir, p.tmp_dir) ||
        kr_is_same_or_ancestor(p.staging_dir, p.tmp_dir)) {
      return kr_cli_fail(
          hLog, "--tmp-dir is unsafe (root or overlaps app/staging/exe): %s",
          p.tmp_dir_utf8);
    }
    // tmp-dir 包含 staging 时，只允许它是 staging 的直接父目录(生产布局 bak/tmp/app)；
    // 防止误传成 bak 之类的祖父目录把整个备份目录递归删掉
    if (kr_is_same_or_ancestor(p.tmp_dir, p.staging_dir)) {
      WCHAR stagingParent[KR_MAX_PATH];
      kr_get_parent_dir_wide(p.staging_dir, stagingParent, KR_MAX_PATH);
      if (_wcsicmp(p.tmp_dir, stagingParent) != 0) {
        return kr_cli_fail(
            hLog, "--tmp-dir must be the direct parent of --staging-dir: %s",
            p.tmp_dir_utf8);
      }
    }
    // tmp-dir 与 app-dir 在不同卷时，文本前缀比较无法识别 UNC/盘符别名，
    // 可能把包含 app 的目录误当无关目录删掉；生产布局同在安装卷，直接拒绝跨卷
    if (!kr_same_volume(p.tmp_dir, p.app_dir)) {
      return kr_cli_fail(
          hLog, "--tmp-dir must be on the same volume as --app-dir");
    }
  }

  // 防范 PID 指向自身：超时强杀会杀掉 spcmd 自己导致整个流程半途而废
  if (p.pid == GetCurrentProcessId()) {
    return kr_cli_fail(
        hLog, "--pid must not be the kill_restart process itself (%lu)", p.pid);
  }

  // 工作目录不能位于会被改名/删除的 app/staging/tmp 目录内
  if (p.has_work_dir &&
      (kr_is_same_or_ancestor(p.app_dir, p.work_dir) ||
       kr_is_same_or_ancestor(p.staging_dir, p.work_dir) ||
       (p.has_tmp_dir && kr_is_same_or_ancestor(p.tmp_dir, p.work_dir)))) {
    return kr_cli_fail(
        hLog,
        "--workdir must not be inside --app-dir/--staging-dir/--tmp-dir: %s",
        p.work_dir_utf8);
  }

  // 同一 app 目录只允许一个 kill_restart 在跑：并发执行会互相改名/清理破坏现场。
  // 用局部互斥锁(按 app 目录名 hash)，先到先得；拿不到锁直接失败退出。
  WCHAR mutexName[64];
  kr_mutex_name(p.app_dir, mutexName, sizeof(mutexName) / sizeof(mutexName[0]));
  HANDLE hMutex = CreateMutexW(NULL, FALSE, mutexName);
  if (hMutex == NULL) {
    DWORD err = GetLastError();
    return kr_cli_fail(hLog, "failed to create mutex (error=%lu)", err);
  }
  DWORD waitRes = WaitForSingleObject(hMutex, 0);
  if (waitRes != WAIT_OBJECT_0 && waitRes != WAIT_ABANDONED) {
    CloseHandle(hMutex);
    return kr_cli_fail(
        hLog, "another kill_restart is running for this app dir: %s",
        p.app_dir_utf8);
  }

  int code = kr_run(&p, hLog);
  // WAIT_OBJECT_0 与 WAIT_ABANDONED 都表示已持有 mutex，必须释放
  ReleaseMutex(hMutex);
  CloseHandle(hMutex);
  if (hLog != INVALID_HANDLE_VALUE) {
    CloseHandle(hLog);
  }
  return code;
}

// H4补充修复：将UTF-8参数转为宽字符并弹出Unicode消息框，
// 避免MessageBoxA在GBK/Big5等ANSI代码页下简繁中文乱码
static int show_message_box_utf8(HWND hwnd, const char *text_utf8,
                                 const char *caption_utf8, UINT type) {
  int text_len = MultiByteToWideChar(CP_UTF8, 0, text_utf8, -1, NULL, 0);
  int cap_len = MultiByteToWideChar(CP_UTF8, 0, caption_utf8, -1, NULL, 0);
  if (text_len <= 0 || cap_len <= 0) {
    // 转换失败时退回ANSI版本
    return MessageBoxA(hwnd, text_utf8, caption_utf8, type);
  }
  WCHAR *wtext = (WCHAR *)malloc(text_len * sizeof(WCHAR));
  WCHAR *wcap = (WCHAR *)malloc(cap_len * sizeof(WCHAR));
  if (!wtext || !wcap) {
    free(wtext);
    free(wcap);
    return MessageBoxA(hwnd, text_utf8, caption_utf8, type);
  }
  MultiByteToWideChar(CP_UTF8, 0, text_utf8, -1, wtext, text_len);
  MultiByteToWideChar(CP_UTF8, 0, caption_utf8, -1, wcap, cap_len);
  int result = MessageBoxW(hwnd, wtext, wcap, type);
  free(wtext);
  free(wcap);
  return result;
}

void cmd_infoboxtop(int argc, char *argv[]) {
  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd infoboxtop --message=message --title=title\n");
      return;
    }
  }

  // 使用统一的参数解析框架
  ParamDefinition param_defs[] = {{"message", NULL, TRUE, FALSE},
                                  {"title", NULL, TRUE, FALSE}};

  ParamContext *context = create_param_context(param_defs, 2);
  if (!context) {
    printf("Error: Failed to create parameter context\n");
    g_cmd_rc = 1;
    return;
  }

  // 解析参数
  parse_parameters(context, argc, argv, 2);
  if (context->parse_error) {
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

  // 获取参数值
  const char *message = get_param_value(context, "message");
  const char *title = get_param_value(context, "title");

  // 添加NULL检查 - 防止空指针解引用
  if (!message) {
    printf("Error: message parameter is required\n");
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }
  if (!title) {
    printf("Error: title parameter is required\n");
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

  // 获取当前活跃窗口句柄，然后在该窗口上显示置顶消息框
  HWND hActiveWnd = GetForegroundWindow();
  if (hActiveWnd == NULL) {
    // 如果无法获取活跃窗口句柄，则在桌面上显示
    hActiveWnd = GetDesktopWindow();
  }

  // 显示置顶消息框（H4补充修复：Unicode版本，简繁中文不乱码）
  show_message_box_utf8(hActiveWnd, message, title,
                        MB_OK | MB_ICONINFORMATION | MB_SYSTEMMODAL);
  printf("Top-most message box displayed\n");

  // 释放参数上下文
  free_param_context(context);
}

void cmd_qboxtop(int argc, char *argv[]) {
  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd qboxtop --message=message --title=title --program=command\n");
      return;
    }
  }

  // 使用统一的参数解析框架
  ParamDefinition param_defs[] = {{"message", NULL, TRUE, FALSE},
                                  {"title", NULL, TRUE, FALSE},
                                  {"program", NULL, TRUE, FALSE}};

  ParamContext *context = create_param_context(param_defs, 3);
  if (!context) {
    printf("Error: Failed to create parameter context\n");
    g_cmd_rc = 1;
    return;
  }

  // 解析参数
  parse_parameters(context, argc, argv, 2);
  if (context->parse_error) {
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

   // 获取参数值
  const char *message = get_param_value(context, "message");
  const char *title = get_param_value(context, "title");
  const char *program = get_param_value(context, "program");

  // 检查必填参数
  if (!message || !title || !program) {
    printf("Error: Missing required parameters\n");
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

  // 获取当前活跃窗口句柄，然后在该窗口上显示置顶消息框
  HWND hActiveWnd = GetForegroundWindow();
  if (hActiveWnd == NULL) {
    // 如果无法获取活跃窗口句柄，则在桌面上显示
    hActiveWnd = GetDesktopWindow();
  }

  // 显示置顶消息框（H4补充修复：Unicode版本，简繁中文不乱码）
  int result = show_message_box_utf8(hActiveWnd, message, title,
                                     MB_YESNO | MB_ICONQUESTION | MB_SYSTEMMODAL);

  if (result == IDYES) {
    // Run the specified program (.bat/.cmd through cmd.exe, others directly)
    if (launch_shell_command_utf8(program, FALSE)) {
      printf("Program '%s' started successfully\n", program);
    } else {
      printf("Error: Failed to start program '%s' (error=%lu)\n", program,
             GetLastError());
      g_cmd_rc = 1;
    }
  } else {
    printf("User chose not to run the program\n");
  }

  // 释放参数上下文
  free_param_context(context);
}

// 辅助函数：从HBITMAP获取图像数据并保存为指定格式
int save_bitmap_as_format(HBITMAP hBitmap, HDC hScreenDC, const char *filename,
                          const char *format, int quality, BOOL quiet) {
  // 获取BITMAP信息
  BITMAP bmp;
  GetObject(hBitmap, sizeof(BITMAP), &bmp);

  // 根据质量设置调整尺寸以减小文件大小
  int width = bmp.bmWidth;
  int height = bmp.bmHeight;

  if (quality < 100) {
    double scale = quality / 100.0;
    width = (int)(width * scale);
    height = (int)(height * scale);
  }

  // 创建缩放后的bitmap（如果需要）
  HDC hMemoryDC = NULL;
  HBITMAP hScaledBitmap = NULL;
  HBITMAP hOldBitmap = NULL;
  HBITMAP hBitmapToSave = hBitmap; // 默认使用原始bitmap

  if (width != bmp.bmWidth || height != bmp.bmHeight) {
    // 需要缩放
    // 创建两个内存DC：一个用于原始图像，一个用于缩放后的图像
    HDC hSrcDC = CreateCompatibleDC(hScreenDC);
    HDC hDstDC = CreateCompatibleDC(hScreenDC);

    hScaledBitmap = CreateCompatibleBitmap(hScreenDC, width, height);
    HBITMAP hOldSrcBitmap = (HBITMAP)SelectObject(hSrcDC, hBitmap);
    HBITMAP hOldDstBitmap = (HBITMAP)SelectObject(hDstDC, hScaledBitmap);

    // 缩放图像
    SetStretchBltMode(hDstDC, HALFTONE);
    StretchBlt(hDstDC, 0, 0, width, height, hSrcDC, 0, 0, bmp.bmWidth,
               bmp.bmHeight, SRCCOPY);

    // 清理资源
    SelectObject(hSrcDC, hOldSrcBitmap);
    SelectObject(hDstDC, hOldDstBitmap);
    DeleteDC(hSrcDC);

    hMemoryDC = hDstDC; // 保存目标DC用于后续GetDIBits调用
    hBitmapToSave = hScaledBitmap;
  } else {
    // 不需要缩放，创建一个DC来选择原始bitmap
    hMemoryDC = CreateCompatibleDC(hScreenDC);
    hOldBitmap = (HBITMAP)SelectObject(hMemoryDC, hBitmap);
  }

  // 从bitmap获取数据
  BITMAPINFOHEADER bi = {0};
  bi.biSize = sizeof(BITMAPINFOHEADER);
  bi.biWidth = width;
  bi.biHeight = -height; // 负值表示顶部到底部的扫描线顺序
  bi.biPlanes = 1;
  bi.biBitCount = 24;
  bi.biCompression = BI_RGB;

  // High #6修复：使用64位计算防止整数溢出
  // 检查width和height是否为正数
  if (width <= 0 || height <= 0) {
    if (!quiet) {
      printf("Error: Invalid bitmap dimensions\n");
    }
    // M2修复：只清理本函数创建的资源，不删除调用方的hBitmap
    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }
    return 0;
  }
  
  // 使用64位计算防止溢出
  unsigned __int64 rowSize = ((unsigned __int64)width * bi.biBitCount + 31) / 32 * 4;
  unsigned __int64 dwBmpSize64 = rowSize * (unsigned __int64)height;
  
  // 检查是否溢出
  if (dwBmpSize64 > 0xFFFFFFFFUL) {
    if (!quiet) {
      printf("Error: Bitmap size too large\n");
    }
    // M2修复：只清理本函数创建的资源，不删除调用方的hBitmap
    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }
    return 0;
  }
  
  DWORD dwBmpSize = (DWORD)dwBmpSize64;

  // M4修复：检查GlobalAlloc/GlobalLock返回值，防止NULL传入GetDIBits
  HANDLE hDIB = GlobalAlloc(GHND, dwBmpSize);
  if (!hDIB) {
    if (!quiet) {
      printf("Error: Memory allocation failed\n");
    }
    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }
    return 0;
  }
  char *lpbitmap = (char *)GlobalLock(hDIB);
  if (!lpbitmap) {
    if (!quiet) {
      printf("Error: Memory allocation failed\n");
    }
    GlobalFree(hDIB);
    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }
    return 0;
  }

  // 检查GetDIBits的返回值
  int getDIBitsResult = GetDIBits(hMemoryDC, hBitmapToSave, 0, (UINT)height,
                                  lpbitmap, (BITMAPINFO *)&bi, DIB_RGB_COLORS);

  // 检查GetDIBits的返回值
  if (getDIBitsResult == 0 || (DWORD)getDIBitsResult == GDI_ERROR) {
    if (!quiet) {
      printf("Error: Failed to get DIB bits in save_bitmap_as_format\n");
    }
    // 清理资源并返回错误
    GlobalUnlock(hDIB);
    GlobalFree(hDIB);

    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }

    return 0; // 返回错误
  }

  // H2修复：DIB的每行按4字节对齐（rowSize），可能与width*3不同（如1366宽度）。
  // 旧实现把整个缓冲区当作连续像素交换BGR/RGB，并用width*3作为stride读取，
  // 导致宽度非4倍数时颜色逐行错乱。
  // 现逐行复制到紧缩缓冲区并同时完成BGR->RGB交换，stbi各格式统一使用该缓冲区。
  char *packed = (char *)malloc((size_t)((unsigned __int64)width * height * 3));
  if (!packed) {
    if (!quiet) {
      printf("Error: Memory allocation failed\n");
    }
    GlobalUnlock(hDIB);
    GlobalFree(hDIB);
    if (hMemoryDC) {
      if (hOldBitmap) {
        SelectObject(hMemoryDC, hOldBitmap);
      }
      if (hScaledBitmap) {
        DeleteObject(hScaledBitmap);
      }
      DeleteDC(hMemoryDC);
    }
    return 0;
  }
  for (int y = 0; y < height; y++) {
    const char *srcRow = lpbitmap + (size_t)y * rowSize;
    char *dstRow = packed + (size_t)y * width * 3;
    for (int x = 0; x < width; x++) {
      dstRow[x * 3 + 0] = srcRow[x * 3 + 2]; // R (交换BGR->RGB)
      dstRow[x * 3 + 1] = srcRow[x * 3 + 1]; // G
      dstRow[x * 3 + 2] = srcRow[x * 3 + 0]; // B
    }
  }

  // 修复：检测全黑画面——锁屏/UAC安全桌面/断开的RDP/服务或计划任务
  // 等非交互会话中截图的典型症状。quiet模式保持静默以保证输出可被脚本解析
  if (!quiet) {
    BOOL all_black = TRUE;
    size_t packed_size = (size_t)width * (size_t)height * 3;
    for (size_t i = 0; i < packed_size; i++) {
      if (packed[i] != 0) {
        all_black = FALSE;
        break;
      }
    }
    if (all_black) {
      printf("Warning: Captured image is completely black. Possible causes: "
             "locked workstation, UAC secure desktop, disconnected RDP "
             "session, or running from a non-interactive session "
             "(service/scheduled task). Screen capture does not require "
             "admin rights.\n");
    }
  }

  // 使用stb_image_write保存为指定格式（packed缓冲区行宽恰为width*3，无填充）
  int result = 0;
  if (strcmp(format, "png") == 0 || strcmp(format, "PNG") == 0) {
    result = stbi_write_png(filename, width, height, 3, packed, width * 3);
    if (result) {
      if (!quiet) {
        if (width != bmp.bmWidth || height != bmp.bmHeight) {
          printf("Screenshot saved to: %s (scaled to %dx%d, as PNG format)\n",
                 filename, width, height);
        } else {
          printf("Screenshot saved to: %s (as PNG format)\n", filename);
        }
      }
    }
  } else if (strcmp(format, "jpg") == 0 || strcmp(format, "JPG") == 0 ||
             strcmp(format, "jpeg") == 0 || strcmp(format, "JPEG") == 0) {
    result = stbi_write_jpg(filename, width, height, 3, packed, quality);
    if (result) {
      if (!quiet) {
        if (width != bmp.bmWidth || height != bmp.bmHeight) {
          printf("Screenshot saved to: %s (scaled to %dx%d, as JPEG format)\n",
                 filename, width, height);
        } else {
          printf("Screenshot saved to: %s (as JPEG format)\n", filename);
        }
      }
    }
  } else { // 默认保存为BMP格式
    result = stbi_write_bmp(filename, width, height, 3, packed);
    if (result) {
      if (!quiet) {
        if (width != bmp.bmWidth || height != bmp.bmHeight) {
          printf("Screenshot saved to: %s (scaled to %dx%d, as BMP format)\n",
                 filename, width, height);
        } else {
          printf("Screenshot saved to: %s (as BMP format)\n", filename);
        }
      }
    }
  }

  if (!result && !quiet) {
    printf("Error: Unable to save screenshot to %s\n", filename);
  }

  // Clean up resources
  free(packed);
  GlobalUnlock(hDIB);
  GlobalFree(hDIB);

  if (hMemoryDC) {
    if (hOldBitmap) {
      SelectObject(hMemoryDC, hOldBitmap);
    }
    if (hScaledBitmap) {
      DeleteObject(hScaledBitmap);
    }
    DeleteDC(hMemoryDC);
  }

  // 清理完成

  return result;
}

// 添加Base64编码函数
static const char base64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                   "abcdefghijklmnopqrstuvwxyz"
                                   "0123456789+/";

char *base64_encode(const unsigned char *data, size_t input_length,
                    size_t *output_length) {
  *output_length = 4 * ((input_length + 2) / 3);

  char *encoded_data = malloc(*output_length + 1);
  if (encoded_data == NULL)
    return NULL;

  for (size_t i = 0, j = 0; i < input_length;) {
    uint32_t octet_a = i < input_length ? data[i++] : 0;
    uint32_t octet_b = i < input_length ? data[i++] : 0;
    uint32_t octet_c = i < input_length ? data[i++] : 0;

    uint32_t triple = (octet_a << 0x10) + (octet_b << 0x08) + octet_c;

    encoded_data[j++] = base64_chars[(triple >> 3 * 6) & 0x3F];
    encoded_data[j++] = base64_chars[(triple >> 2 * 6) & 0x3F];
    encoded_data[j++] = base64_chars[(triple >> 1 * 6) & 0x3F];
    encoded_data[j++] = base64_chars[(triple >> 0 * 6) & 0x3F];
  }

  for (size_t i = 0; i < (3 - (input_length % 3)) % 3; i++) {
    encoded_data[*output_length - 1 - i] = '=';
  }

  encoded_data[*output_length] = '\0';
  return encoded_data;
}

// 系统变量解析函数实现
char *resolve_system_variables(const char *input) {
  if (!input)
    return NULL;

  // 计算输出缓冲区大小（使用较小的初始缓冲区）
  size_t input_len = strlen(input);
  size_t buffer_size = input_len + 256; // 较小的初始缓冲区
  char *output = (char *)malloc(buffer_size);
  if (!output)
    return NULL;

  size_t out_pos = 0;
  size_t in_pos = 0;

   while (in_pos < input_len) {
    if (in_pos + 1 < input_len && input[in_pos] == '[' && input[in_pos + 1] == '%') {
      // 查找变量结束标记 %]
      size_t var_start = in_pos + 2;
      size_t var_end = var_start;

      while (var_end + 1 < input_len &&
             (input[var_end] != '%' || input[var_end + 1] != ']')) {
        var_end++;
      }

      if (var_end + 1 < input_len && input[var_end] == '%' &&
          input[var_end + 1] == ']') {
        // 找到了完整的变量格式
        char var_name[256] = {0};
        size_t var_len = var_end - var_start;
        if (var_len < sizeof(var_name) - 1) {
          strncpy(var_name, &input[var_start], var_len);
          var_name[var_len] = '\0'; // 确保字符串结束

          // 解析变量
          char *var_value = NULL;

          // 处理不同类型的变量（统一走 W API + UTF-8 输出，检查返回值）
          if (strncmp(var_name, "folder.", 7) == 0) {
            char *folder_type = var_name + 7;
            WCHAR wpath[MAX_PATH] = {0};
            BOOL ok = FALSE;

            if (strcmp(folder_type, "desktop") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_DESKTOPDIRECTORY,
                                              NULL, SHGFP_TYPE_CURRENT, wpath));
            } else if (strcmp(folder_type, "programs") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAMS, NULL,
                                              SHGFP_TYPE_CURRENT, wpath));
            } else if (strcmp(folder_type, "start_menu") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_STARTMENU, NULL,
                                              SHGFP_TYPE_CURRENT, wpath));
            } else if (strcmp(folder_type, "startup") == 0) {
              ok = GetStartupPathW(FALSE, wpath, MAX_PATH);
            } else if (strcmp(folder_type, "appdata") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL,
                                              SHGFP_TYPE_CURRENT, wpath));
            } else if (strcmp(folder_type, "mydocuments") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL,
                                              SHGFP_TYPE_CURRENT, wpath));
            } else if (strcmp(folder_type, "windows") == 0) {
              ok = GetWindowsDirectoryW(wpath, MAX_PATH) > 0;
            } else if (strcmp(folder_type, "system") == 0) {
              ok = GetSystemDirectoryW(wpath, MAX_PATH) > 0;
            } else if (strcmp(folder_type, "programfiles") == 0) {
              ok = SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL,
                                              SHGFP_TYPE_CURRENT, wpath));
            }
            if (ok) {
              var_value = w_to_u8(wpath);
            }
          } else if (strncmp(var_name, "sys.", 4) == 0) {
            char *env_var = var_name + 4;
            char *env_value = getenv(env_var);
            if (env_value) {
              var_value = _strdup(env_value);
            }
          }

          // 如果找到了变量值，则替换
          if (var_value) {
            size_t value_len = strlen(var_value);
            // 检查缓冲区大小，如果不够则重新分配
            if (out_pos + value_len >= buffer_size) {
              size_t new_size = buffer_size + value_len + 128;
              char *new_output = (char *)realloc(output, new_size);
              if (!new_output) {
                free(output);
                free(var_value);
                return NULL;
              }
              output = new_output;
              buffer_size = new_size;
            }
            strncpy(&output[out_pos], var_value, buffer_size - out_pos - 1);
            output[buffer_size - 1] = '\0';
            out_pos += value_len;
            free(var_value);

            // 跳过已处理的变量部分（包括结束标记%]）
            in_pos = var_end + 2;
          } else {
            // 如果未识别变量，保留原样
            size_t copy_len = var_end - in_pos + 2;
            // 检查缓冲区大小
            if (out_pos + copy_len >= buffer_size) {
              size_t new_size = buffer_size + copy_len + 128;
              char *new_output = (char *)realloc(output, new_size);
              if (!new_output) {
                free(output);
                return NULL;
              }
              output = new_output;
              buffer_size = new_size;
            }
            strncpy(&output[out_pos], &input[in_pos], copy_len);
            out_pos += copy_len;
            in_pos = var_end + 2;
          }
        } else {
          // 变量名太长，保留原样
          size_t copy_len = var_end - in_pos + 2;
          // 检查缓冲区大小
          if (out_pos + copy_len >= buffer_size) {
            size_t new_size = buffer_size + copy_len + 128;
            char *new_output = (char *)realloc(output, new_size);
            if (!new_output) {
              free(output);
              return NULL;
            }
            output = new_output;
            buffer_size = new_size;
          }
          strncpy(&output[out_pos], &input[in_pos], copy_len);
          out_pos += copy_len;
          in_pos = var_end + 2;
        }
      } else {
        // 未找到结束标记，保留[%
        // 检查缓冲区大小
        if (out_pos + 2 >= buffer_size) {
          size_t new_size = buffer_size + 256;
          char *new_output = (char *)realloc(output, new_size);
          if (!new_output) {
            free(output);
            return NULL;
          }
          output = new_output;
          buffer_size = new_size;
        }
        output[out_pos++] = input[in_pos++];
        output[out_pos++] = input[in_pos++];
      }
    } else {
      // 普通字符，直接复制
      // 检查缓冲区大小
      if (out_pos >= buffer_size - 1) { // 留一个字符的空间给结尾\0
        size_t new_size = buffer_size + 256;
        char *new_output = (char *)realloc(output, new_size);
        if (!new_output) {
          free(output);
          return NULL;
        }
        output = new_output;
        buffer_size = new_size;
      }
      output[out_pos++] = input[in_pos++];
    }
  }

  // 确保字符串结尾
  if (out_pos < buffer_size) {
    output[out_pos] = '\0';
  } else {
    // 这种情况不应该发生，因为我们一直在检查缓冲区大小
    free(output);
    return NULL;
  }

  return output;
}

void save_as_base64_data(const char *bitmap_data, DWORD data_size,
                         const char *filename) {
  size_t encoded_length;
  char *base64_data = base64_encode((const unsigned char *)bitmap_data,
                                    data_size, &encoded_length);

  if (base64_data == NULL) {
    printf("Error: Unable to encode data as Base64\n");
    return;
  }

  // Save base64 encoded data to file
  WCHAR *filenameW = u8_to_w(filename);
  HANDLE hFile = INVALID_HANDLE_VALUE;
  if (filenameW) {
    hFile = CreateFileW(filenameW, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    free(filenameW);
  }
  if (hFile != INVALID_HANDLE_VALUE) {
    DWORD dwBytesWritten;
    WriteFile(hFile, base64_data, (DWORD)encoded_length, &dwBytesWritten, NULL);
    CloseHandle(hFile);
    printf("Screenshot Base64 data saved to: %s\n", filename);
  } else {
    printf("Error: Unable to save Base64 data to %s\n", filename);
    g_cmd_rc = 1;
  }

  free(base64_data);
}

// 枚举窗口回调函数
BOOL CALLBACK EnumWindowsProcDisable(HWND hwnd, LPARAM lParam) {
  (void)lParam; // 防止未使用参数警告
  if (IsWindowVisible(hwnd)) {
    EnableWindow(hwnd, FALSE);
  }
  return TRUE;
}

BOOL CALLBACK EnumWindowsProcEnable(HWND hwnd, LPARAM lParam) {
  (void)lParam; // 防止未使用参数警告
  EnableWindow(hwnd, TRUE);
  return TRUE;
}

// 根据可执行文件名获取窗口句柄的枚举回调数据结构
typedef struct {
  ProcessIdList *pidList;
  int matchCount;
} GetHWNDData;

// 枚举窗口回调 - 匹配 PID 并打印 HWND
BOOL CALLBACK EnumWindowsProcGetHWND(HWND hwnd, LPARAM lParam) {
  GetHWNDData *data = (GetHWNDData *)lParam;
  DWORD windowPID = 0;

  GetWindowThreadProcessId(hwnd, &windowPID);

  if (windowPID > 0) {
    // 检查此窗口的 PID 是否与目标进程列表中的 PID 匹配
    for (int i = 0; i < data->pidList->count; i++) {
      if (data->pidList->pids[i] == windowPID) {
        if (IsWindowVisible(hwnd)) {
          // USER句柄即使在64位下也只有32位有效位，截断到unsigned long与
          // 文档化的 0xXXXXXXXX 输出格式在两种架构下保持一致
          printf("0x%08lX\n", (unsigned long)(DWORD_PTR)hwnd);
          data->matchCount++;
        }
        break; // 每个窗口最多一个匹配的 PID
      }
    }
  }

  return TRUE; // 继续枚举
}

// 根据颜色名称查找RGB值
// L8修复：未识别的颜色名返回FALSE，由调用方保留默认色，
// 避免--textcolor拼写错误时静默变白色导致白底白字
static BOOL lookup_color(const char *colorName, COLORREF *out) {
  if (_stricmp(colorName, "white") == 0)
    *out = RGB(255, 255, 255);
  else if (_stricmp(colorName, "black") == 0)
    *out = RGB(0, 0, 0);
  else if (_stricmp(colorName, "red") == 0)
    *out = RGB(255, 0, 0);
  else if (_stricmp(colorName, "green") == 0)
    *out = RGB(0, 255, 0);
  else if (_stricmp(colorName, "blue") == 0)
    *out = RGB(0, 0, 255);
  else if (_stricmp(colorName, "yellow") == 0)
    *out = RGB(255, 255, 0);
  else if (_stricmp(colorName, "cyan") == 0)
    *out = RGB(0, 255, 255);
  else if (_stricmp(colorName, "magenta") == 0)
    *out = RGB(255, 0, 255);
  else if (_stricmp(colorName, "gray") == 0)
    *out = RGB(128, 128, 128);
  else if (_stricmp(colorName, "lightgray") == 0)
    *out = RGB(211, 211, 211);
  else if (_stricmp(colorName, "darkgray") == 0)
    *out = RGB(169, 169, 169);
  else if (_stricmp(colorName, "orange") == 0)
    *out = RGB(255, 165, 0);
  else if (_stricmp(colorName, "purple") == 0)
    *out = RGB(128, 0, 128);
  else if (_stricmp(colorName, "brown") == 0)
    *out = RGB(165, 42, 42);
  else if (_stricmp(colorName, "pink") == 0)
    *out = RGB(255, 192, 203);
  else if (_stricmp(colorName, "lime") == 0)
    *out = RGB(0, 255, 0);
  else if (_stricmp(colorName, "navy") == 0)
    *out = RGB(0, 0, 128);
  else if (_stricmp(colorName, "teal") == 0)
    *out = RGB(0, 128, 128);
  else if (_stricmp(colorName, "olive") == 0)
    *out = RGB(128, 128, 0);
  else
    return FALSE;
  return TRUE;
}

// 自定义弹窗窗口过程函数
LRESULT CALLBACK WindowWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                               LPARAM lParam) {
  static WindowParams *params = NULL;
  static HFONT hFont = NULL;
  static BOOL usingStockFont = FALSE;  // 标记是否使用了库存字体
  static HWND hButton = NULL;
  static BOOL flashTimerActive = FALSE; // 闪亮定时器状态
  static UINT_PTR flashTimerId = 0;     // 闪亮定时器ID

  switch (msg) {
  case WM_CREATE: {
    // 获取传递的参数
    CREATESTRUCT *pcs = (CREATESTRUCT *)lParam;
    params = (WindowParams *)pcs->lpCreateParams;
    usingStockFont = FALSE;  // 重置库存字体标记

    // 调试输出
    if (params) {
      // 初始化文字颜色为黑色（如果未指定）
      if (params->textColor == 0) {
        params->textColor = RGB(0, 0, 0); // 默认黑色
      }
    }

    // 如果用户指定的字体不可用或未指定，尝试使用微软雅黑（使用Unicode版本确保中文支持）
    if (!hFont) {
      hFont = CreateFontW(params ? params->fontSize : 18, 0, 0, 0,
                          params && params->bold ? FW_BOLD : FW_NORMAL, FALSE,
                          FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                          DEFAULT_PITCH | FF_SWISS, L"微软雅黑");
    }

    // 如果微软雅黑不可用，尝试使用宋体
    if (!hFont) {
      hFont = CreateFontW(params ? params->fontSize : 18, 0, 0, 0,
                          params && params->bold ? FW_BOLD : FW_NORMAL, FALSE,
                          FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                          DEFAULT_PITCH | FF_SWISS, L"宋体");
    }

    // 如果宋体不可用，尝试使用黑体
    if (!hFont) {
      hFont = CreateFontW(params ? params->fontSize : 18, 0, 0, 0,
                          params && params->bold ? FW_BOLD : FW_NORMAL, FALSE,
                          FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                          DEFAULT_PITCH | FF_SWISS, L"黑体");
    }

    // 如果以上字体都不可用，使用系统默认GUI字体
    if (!hFont) {
      hFont = GetStockObject(DEFAULT_GUI_FONT);
      usingStockFont = TRUE;  // 标记使用了库存字体
    }

    // 加载系统信息图标
    HICON hIcon = LoadIcon(NULL, IDI_INFORMATION);
    if (hIcon) {
      // 设置大图标
      SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
      // 设置小图标
      SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
    }

    // 创建确认按钮，使用宽字符确保中文支持
    wchar_t buttonText[] = L"确定";
    hButton =
        CreateWindowW(L"BUTTON", buttonText,
                      WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON, 0,
                      0, 80, 30, hwnd, (HMENU)1, pcs->hInstance, NULL);

    // 设置按钮字体
    if (hFont) {
      SendMessage(hButton, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // 如果是模态窗口，启动闪亮定时器（每2秒闪亮一次）
    if (params && params->modal) {
      flashTimerId = SetTimer(hwnd, 1, 2000, NULL);
      flashTimerActive = TRUE;

      // 立即闪亮一次以吸引用户注意
      FLASHWINFO fwi;
      fwi.cbSize = sizeof(FLASHWINFO);
      fwi.hwnd = hwnd;
      fwi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG; // 闪亮整个窗口，不抢占焦点
      fwi.uCount = 2;                              // 闪亮2次
      fwi.dwTimeout = 0;                           // 使用默认时间间隔
      FlashWindowEx(&fwi);
    }

    break;
  }

  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    // 添加空指针检查
    if (!params) {
      EndPaint(hwnd, &ps);
      break;
    }

    // 获取客户区大小
    RECT rect;
    GetClientRect(hwnd, &rect);

    // 创建画笔和画刷
    HBRUSH hBrush = CreateSolidBrush(params->bgColor);
    HPEN hPen = CreatePen(PS_SOLID, 1, params->bgColor);

    // 选择画笔和画刷到设备上下文
    HGDIOBJ oldBrush = SelectObject(hdc, hBrush);
    HGDIOBJ oldPen = SelectObject(hdc, hPen);

    // 填充整个客户区背景
    Rectangle(hdc, rect.left, rect.top, rect.right, rect.bottom);

    // 恢复旧的画笔和画刷
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);

    // 删除画笔和画刷
    DeleteObject(hBrush);
    DeleteObject(hPen);

    // 设置文本颜色和背景模式
    SetTextColor(hdc, params->textColor);
    SetBkMode(hdc, TRANSPARENT);

    // 选择字体
    if (hFont) {
      SelectObject(hdc, hFont);
    }

    // 直接使用处理后的文本
    char *displayText = params->text;

    // 计算文本绘制区域以实现真正的垂直居中
    RECT textRect = rect;
    // 为按钮留出空间（按钮高度30像素 + 边距10像素）
    textRect.bottom -= 40;

    // 计算文本实际占用的矩形区域
    RECT calcRect = textRect;

    // 将ANSI文本转换为宽字符以支持中文显示
    // 使用params中指定的代码页，支持UTF-8、GBK、BIG5等编码
    int wideCharLen = MultiByteToWideChar(params->codePage, 0, displayText, -1, NULL, 0);
    
    // 只有在成功获取到所需长度时才分配内存并进行转换
    if (wideCharLen > 0) {
      wchar_t *wideDisplayText = (wchar_t *)malloc(wideCharLen * sizeof(wchar_t));
      if (wideDisplayText) {
        // 执行实际的转换
        int result = MultiByteToWideChar(params->codePage, 0, displayText, -1, wideDisplayText, wideCharLen);
        
        // 只有转换成功才进行绘制
        if (result > 0) {
          // 使用Unicode版本的DrawTextW来计算文本区域
          DrawTextW(hdc, wideDisplayText, -1, &calcRect,
                    DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_CALCRECT);

          // 调整垂直位置以实现居中
          int textHeight = calcRect.bottom - calcRect.top;
          int availableHeight = textRect.bottom - textRect.top;
          if (textHeight < availableHeight) {
            int offset = (availableHeight - textHeight) / 2;
            textRect.top += offset;
            textRect.bottom = textRect.top + textHeight;
          }

          // 使用Unicode版本的DrawTextW来绘制文本
          DrawTextW(hdc, wideDisplayText, -1, &textRect,
                    DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL);
        }
        
        // 释放宽字符内存
        free(wideDisplayText);
      }
    }

    EndPaint(hwnd, &ps);
    break;
  }

   case WM_COMMAND: {
    if (LOWORD(wParam) == 1) { // 点击了确认按钮
       // 如果有onClickCommand，执行它
      if (params && params->onClickCommand && params->onClickCommand[0] != '\0') {
        printf("Executing on-click command: %s\n", params->onClickCommand);
        if (!launch_shell_command_utf8(params->onClickCommand, TRUE)) {
          printf("Error: Failed to execute on-click command (error=%lu)\n",
                 GetLastError());
        }
      }
      DestroyWindow(hwnd);
    }
    break;
   }

  case WM_SIZE: {
    // 调整按钮位置到窗口底部居中
    RECT rcClient;
    GetClientRect(hwnd, &rcClient);

    // 计算按钮位置，使其在底部居中
    int buttonWidth = 80;
    int buttonHeight = 30;
    int buttonX = (rcClient.right - buttonWidth) / 2;  // 水平居中
    int buttonY = rcClient.bottom - buttonHeight - 10; // 底部留10像素边距

    // 移动按钮到计算出的位置
    if (hButton) {
      MoveWindow(hButton, buttonX, buttonY, buttonWidth, buttonHeight, TRUE);
    }
    break;
  }

  case WM_TIMER: {
    if (wParam == 1) { // 闪亮定时器
      // 使窗口闪亮以提醒用户注意
      FLASHWINFO fwi;
      fwi.cbSize = sizeof(FLASHWINFO);
      fwi.hwnd = hwnd;
      fwi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG; // 闪亮整个窗口，不抢占焦点
      fwi.uCount = 3;                              // 闪亮3次
      fwi.dwTimeout = 0;                           // 使用默认时间间隔
      FlashWindowEx(&fwi);
    }
    break;
  }

  case WM_NCHITTEST: {
    // 如果禁止拖拽，阻止窗口移动
    if (params && params->noDrag) {
      return HTCLIENT;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
  }

  case WM_DESTROY: {
    // 销毁按钮窗口
    if (hButton) {
      DestroyWindow(hButton);
      hButton = NULL;
    }

    // 清理字体资源 - 仅删除自己创建的字体，不删除库存对象
    if (hFont && !usingStockFont) {
      DeleteObject(hFont);
      hFont = NULL;
    }

    // 清理定时器
    if (flashTimerActive) {
      KillTimer(hwnd, flashTimerId);
      flashTimerActive = FALSE;
    }

    PostQuitMessage(0);
    break;
  }

  default:
    return DefWindowProc(hwnd, msg, wParam, lParam);
  }
  return 0;
}

void cmd_window(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd window --text=message [--title=title] [--width=100-2000] [--height=100-2000] [--fontsize=8-72] [--bgcolor=color] [--textcolor=color] [--bold] [--modal] [--nodrag] [--onclick=command] [--encoding=utf8|gbk|big5|auto]\n");
      printf("Colors: name (white,black,red,...) or \"r,g,b\"\n");
      return;
    }
  }

  // Parse parameters
  char *message = NULL;
  char title[256] = "SYSTEM INFORMATION";
  int width = 600;
  int height = 400;
  int fontSize = 18;
  COLORREF bgColor = RGB(255, 255, 255); // 默认白色背景
  COLORREF textColor = RGB(0, 0, 0);     // 默认黑色文字
   BOOL modal = FALSE;
  BOOL noDrag = FALSE;
  BOOL bold = FALSE;
  BOOL hasText = FALSE;
  BOOL hasOnClick = FALSE;
  const char *onClickCommand = NULL;
  UINT codePage = CP_UTF8; // 默认使用UTF-8编码，解决跨地区乱码问题

  // 解析所有参数
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--text=", 7) == 0) {
      message = argv[i] + 7;
      hasText = TRUE;
    } else if (strncmp(argv[i], "--title=", 8) == 0) {
      strncpy(title, argv[i] + 8, sizeof(title) - 1);
      title[sizeof(title) - 1] = '\0';
    } else if (strncmp(argv[i], "--width=", 8) == 0) {
      width = safe_strtoi(argv[i] + 8, 100, 2000, 600);
    } else if (strncmp(argv[i], "--height=", 9) == 0) {
      height = safe_strtoi(argv[i] + 9, 100, 2000, 400);
    } else if (strncmp(argv[i], "--fontsize=", 11) == 0) {
      fontSize = safe_strtoi(argv[i] + 11, 8, 72, 18);
    } else if (strncmp(argv[i], "--bgcolor=", 10) == 0) {
      char *colorStr = argv[i] + 10;
      // 检查是否是RGB格式 (r,g,b)
      if (strchr(colorStr, ',') != NULL) {
        int r, g, b;
        if (sscanf(colorStr, "%d,%d,%d", &r, &g, &b) == 3) {
          // 确保RGB值在有效范围内
          if (r < 0)
            r = 0;
          if (r > 255)
            r = 255;
          if (g < 0)
            g = 0;
          if (g > 255)
            g = 255;
          if (b < 0)
            b = 0;
          if (b > 255)
            b = 255;
          bgColor = RGB(r, g, b);
        } else {
          printf("Warning: Invalid RGB color '%s', keeping default background color\n", colorStr);
        }
      } else if (!lookup_color(colorStr, &bgColor)) {
        printf("Warning: Unknown color name '%s', keeping default background color\n", colorStr);
      }
    } else if (strncmp(argv[i], "--textcolor=", 12) == 0) {
      char *colorStr = argv[i] + 12;
      // 检查是否是RGB格式 (r,g,b)
      if (strchr(colorStr, ',') != NULL) {
        int r, g, b;
        if (sscanf(colorStr, "%d,%d,%d", &r, &g, &b) == 3) {
          // 确保RGB值在有效范围内
          if (r < 0)
            r = 0;
          if (r > 255)
            r = 255;
          if (g < 0)
            g = 0;
          if (g > 255)
            g = 255;
          if (b < 0)
            b = 0;
          if (b > 255)
            b = 255;
          textColor = RGB(r, g, b);
        } else {
          printf("Warning: Invalid RGB color '%s', keeping default text color\n", colorStr);
        }
      } else if (!lookup_color(colorStr, &textColor)) {
        printf("Warning: Unknown color name '%s', keeping default text color\n", colorStr);
      }
    } else if (strcmp(argv[i], "--bold") == 0) {
      bold = TRUE;
    } else if (strcmp(argv[i], "--modal") == 0) {
      modal = TRUE;
    } else if (strcmp(argv[i], "--nodrag") == 0) {
      noDrag = TRUE;
     } else if (strncmp(argv[i], "--encoding=", 11) == 0) {
       char *encoding = argv[i] + 11;
       if (strcmp(encoding, "utf8") == 0 || strcmp(encoding, "utf-8") == 0) {
         codePage = CP_UTF8;
       } else if (strcmp(encoding, "gbk") == 0 || strcmp(encoding, "gb2312") == 0) {
         codePage = 936; // GBK
       } else if (strcmp(encoding, "big5") == 0) {
         codePage = 950; // BIG5
       } else if (strcmp(encoding, "auto") == 0) {
         codePage = CP_ACP; // 自动检测
       } else {
         // 未知编码，默认UTF-8
         codePage = CP_UTF8;
       }
     } else if (strncmp(argv[i], "--onclick=", 10) == 0) {
       hasOnClick = TRUE;
       onClickCommand = argv[i] + 10;
     } else {
       printf("Error: unknown argument: %s\n", argv[i]);
       g_cmd_rc = 1;
       return;
     }
   }

  // Check if required parameters are provided
  if (!hasText) {
    printf("Error: Text parameter is required.\n");
    g_cmd_rc = 1;
    return;
  }

  // 处理命令行参数中的换行符（将\\n替换为\n）
  char *processedMessage = (char *)malloc(strlen(message) * 2 + 1);
  if (!processedMessage) {
    printf("Error: Memory allocation failed\n");
    g_cmd_rc = 1;
    return;
  }
  int j = 0;
  for (int i = 0; message[i] != '\0'; i++) {
    if (message[i] == '\\' && message[i + 1] == 'n') {
      processedMessage[j++] = '\n';
      i++; // 跳过'n'
    } else {
      processedMessage[j++] = message[i];
    }
  }
  processedMessage[j] = '\0';

  // 如果是模态弹窗，禁用所有其他窗口
  if (modal) {
    EnumWindows(EnumWindowsProcDisable, (LPARAM)NULL);
  }

  // 创建窗口参数结构
  WindowParams *params = (WindowParams *)malloc(sizeof(WindowParams));
  if (!params) {
    printf("Error: Memory allocation failed.\n");
    free(processedMessage);
    if (modal) {
      EnumWindows(EnumWindowsProcEnable, (LPARAM)NULL);
    }
    g_cmd_rc = 1;
    return;
  }

   // 初始化参数
  params->text = processedMessage;
  params->fontSize = fontSize;
  params->bgColor = bgColor;
  params->textColor = textColor;
  params->modal = modal;
  params->noDrag = noDrag;
  params->bold = bold;
  params->codePage = codePage;
  params->onClickCommand = NULL;

  if (hasOnClick && onClickCommand) {
    size_t cmdLen = strlen(onClickCommand);
    params->onClickCommand = (char*)malloc(cmdLen + 1);
    if (params->onClickCommand) {
      strncpy(params->onClickCommand, onClickCommand, cmdLen);
      params->onClickCommand[cmdLen] = '\0';
    }
  }

  // 注册窗口类
  WNDCLASSA wc = {0};
  wc.lpfnWndProc = WindowWndProc;
  wc.hInstance = GetModuleHandle(NULL);
  wc.lpszClassName = "SPCMDWindowClass_v1";
  wc.hbrBackground = CreateSolidBrush(bgColor); // 使用指定的背景色
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hIcon = LoadIconA(GetModuleHandle(NULL), MAKEINTRESOURCEA(IDI_ICON1));

  RegisterClassA(&wc);

  // 计算窗口位置，使其居中显示
  int screenWidth = GetSystemMetrics(SM_CXSCREEN);
  int screenHeight = GetSystemMetrics(SM_CYSCREEN);
  int x = (screenWidth - width) / 2;
  int y = (screenHeight - height) / 2;

  // 将UTF-8标题转换为ANSI（用于CreateWindowExA）
  // 注意：命令行参数经过WinMain已转换为UTF-8，所以使用CP_UTF8解码
  // --encoding参数仅用于从文件读取的文本内容
  int titleLen = MultiByteToWideChar(CP_UTF8, 0, title, -1, NULL, 0);
  wchar_t *wideTitle = (wchar_t *)malloc(titleLen * sizeof(wchar_t));
  if (!wideTitle) {
    printf("Error: Memory allocation failed\n");
    // 清理已分配的资源
    DeleteObject((HBRUSH)wc.hbrBackground);
    UnregisterClassA("SPCMDWindowClass_v1", GetModuleHandle(NULL));
    if (params->onClickCommand) {
      free(params->onClickCommand);
    }
    free(params);
    free(processedMessage);
    if (modal) {
      EnumWindows(EnumWindowsProcEnable, (LPARAM)NULL);
    }
    g_cmd_rc = 1;
    return;
  }
  MultiByteToWideChar(CP_UTF8, 0, title, -1, wideTitle, titleLen);
  int ansiLen = WideCharToMultiByte(CP_ACP, 0, wideTitle, -1, NULL, 0, NULL, NULL);
  char *ansiTitle = (char *)malloc(ansiLen);
  if (!ansiTitle) {
    printf("Error: Memory allocation failed\n");
    // 清理已分配的资源
    free(wideTitle);
    DeleteObject((HBRUSH)wc.hbrBackground);
    UnregisterClassA("SPCMDWindowClass_v1", GetModuleHandle(NULL));
    if (params->onClickCommand) {
      free(params->onClickCommand);
    }
    free(params);
    free(processedMessage);
    if (modal) {
      EnumWindows(EnumWindowsProcEnable, (LPARAM)NULL);
    }
    g_cmd_rc = 1;
    return;
  }
  WideCharToMultiByte(CP_ACP, 0, wideTitle, -1, ansiTitle, ansiLen, NULL, NULL);
  strncpy(title, ansiTitle, sizeof(title) - 1);
  title[sizeof(title) - 1] = '\0';
  free(ansiTitle);
  free(wideTitle);

   // 创建窗口
  HWND hwnd = CreateWindowExA(WS_EX_TOPMOST | WS_EX_APPWINDOW, // 强制顶层显示
                  "SPCMDWindowClass_v1",
                  title, // 使用转换后的ANSI标题
                  noDrag ? (WS_POPUP | WS_SYSMENU | WS_VISIBLE)
                         : // 禁止拖拽时使用弹出窗口样式
                      (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                       WS_VISIBLE), // 正常情况显示标题栏
                  x, y, width, height, NULL, NULL, GetModuleHandle(NULL),
                  params);

  if (!hwnd) {
    printf("Error: Failed to create window, error: %lu\n", GetLastError());
    DeleteObject((HBRUSH)wc.hbrBackground);
    UnregisterClassA("SPCMDWindowClass_v1", GetModuleHandle(NULL));
    free(params);
    free(processedMessage);
    if (modal) {
      EnumWindows(EnumWindowsProcEnable, (LPARAM)NULL);
    }
    g_cmd_rc = 1;
    return;
  }

  // 常驻消息循环：脱离此前附加的父控制台，避免关闭控制台/Ctrl+C 波及本进程
  FreeConsole();

  // 消息循环
  MSG msg;
  int ret;
  while ((ret = GetMessage(&msg, NULL, 0, 0)) != 0) {
    if (ret == -1) {
      break;
    }
    if (msg.message == WM_QUIT) {
      break;
    }
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

   // 注销窗口类前删除背景画刷
  DeleteObject((HBRUSH)wc.hbrBackground);
  UnregisterClassA("SPCMDWindowClass_v1", GetModuleHandle(NULL));

  // 如果是模态弹窗，重新启用所有窗口
  if (modal) {
    EnumWindows(EnumWindowsProcEnable, (LPARAM)NULL);
  }

   // 清理资源
  if (params->onClickCommand) {
    free(params->onClickCommand);
  }
  free(params);
  free(processedMessage);
}

// 检查当前进程是否以管理员权限运行
BOOL IsRunAsAdmin() {
  BOOL fIsRunAsAdmin = FALSE;
  DWORD dwError = ERROR_SUCCESS;
  PSID pAdministratorsGroup = NULL;

  // 创建管理员组SID
  SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
  if (!AllocateAndInitializeSid(&NtAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0,
                                &pAdministratorsGroup)) {
    dwError = GetLastError();
    // 在SID操作失败时，确保返回FALSE而不是未定义的行为
    fIsRunAsAdmin = FALSE;
    goto Cleanup;
  }

  // 检查令牌是否包含管理员组
  if (!CheckTokenMembership(NULL, pAdministratorsGroup, &fIsRunAsAdmin)) {
    dwError = GetLastError();
    // 在检查令牌失败时，确保返回FALSE而不是未定义的行为
    fIsRunAsAdmin = FALSE;
    goto Cleanup;
  }

Cleanup:
  // 清理资源
  if (pAdministratorsGroup) {
    FreeSid(pAdministratorsGroup);
    pAdministratorsGroup = NULL;
  }

  // 忽略ERROR_NO_TOKEN错误，这是正常情况
  if (ERROR_NO_TOKEN == dwError) {
    dwError = ERROR_SUCCESS;
  }

  // 如果有错误且不是ERROR_NO_TOKEN，则返回FALSE表示检查失败
  if (dwError != ERROR_SUCCESS) {
    return FALSE;
  }

  return fIsRunAsAdmin;
}

// 兼容Windows XP/Vista/7/10/11获取开机自启目录（返回 UTF-8 路径，内部用 W API）
BOOL GetStartupPath(BOOL forAllUsers, char *path, int pathSize) {
  WCHAR wpath[MAX_PATH];
  if (!GetStartupPathW(forAllUsers, wpath, MAX_PATH)) {
    return FALSE;
  }
  int n = WideCharToMultiByte(CP_UTF8, 0, wpath, -1, path, pathSize, NULL, NULL);
  return n > 0;
}

// 获取开机自启目录（宽字符版）；XP 用 CSIDL，Vista+ 用已知文件夹 API
BOOL GetStartupPathW(BOOL forAllUsers, WCHAR *path, int pathSize) {
  if (forAllUsers) {
    // Windows Vista+ 使用新的API
    typedef HRESULT(WINAPI * PFN_SHGetKnownFolderPath)(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR *);
    PFN_SHGetKnownFolderPath pfnSHGetKnownFolderPath = (PFN_SHGetKnownFolderPath)
      GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHGetKnownFolderPath");
    if (pfnSHGetKnownFolderPath) {
      PWSTR pwStr = NULL;
      HRESULT hr = pfnSHGetKnownFolderPath((REFKNOWNFOLDERID)&FOLDERID_CommonStartup, 0, NULL, &pwStr);
      if (SUCCEEDED(hr) && pwStr) {
        wcsncpy(path, pwStr, pathSize - 1);
        path[pathSize - 1] = L'\0';
        CoTaskMemFree(pwStr);
        return TRUE;
      }
    }
  } else {
    // Windows Vista+ 使用新的API
    typedef HRESULT(WINAPI * PFN_SHGetKnownFolderPath)(REFKNOWNFOLDERID, DWORD, HANDLE, PWSTR *);
    PFN_SHGetKnownFolderPath pfnSHGetKnownFolderPath = (PFN_SHGetKnownFolderPath)
      GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHGetKnownFolderPath");
    if (pfnSHGetKnownFolderPath) {
      PWSTR pwStr = NULL;
      HRESULT hr = pfnSHGetKnownFolderPath((REFKNOWNFOLDERID)&FOLDERID_Startup, 0, NULL, &pwStr);
      if (SUCCEEDED(hr) && pwStr) {
        wcsncpy(path, pwStr, pathSize - 1);
        path[pathSize - 1] = L'\0';
        CoTaskMemFree(pwStr);
        return TRUE;
      }
    }
  }
  // Windows XP 使用旧API
  if (SUCCEEDED(SHGetFolderPathW(NULL,
                                 forAllUsers ? CSIDL_COMMON_STARTUP : CSIDL_STARTUP,
                                 NULL, SHGFP_TYPE_CURRENT, path))) {
    return TRUE;
  }
  return FALSE;
}

// 提升权限并重新运行程序
BOOL ElevatePrivileges(int argc, char *argv[]) {
  wchar_t szPath[MAX_PATH];
  wchar_t szCmdLine[2048] = {0};
  size_t remainingSpace = sizeof(szCmdLine) / sizeof(wchar_t) - 1;  // 留一个字节给\0
  size_t written = 0;

  // 获取当前程序路径
  if (!GetModuleFileNameW(NULL, szPath, MAX_PATH)) {
    return FALSE;
  }

  // 构建命令行参数，使用 snwprintf 替代 wcscat
  int result = _snwprintf(szCmdLine, remainingSpace, L"\"%s\" ", szPath);
  if (result < 0) {
    printf("Error: Command line too long\n");
    return FALSE;
  }
  
  written = result;
  remainingSpace -= written;

  // 添加原始参数（使用UTF-8编码以支持中文路径）
  for (int i = 1; i < argc; i++) {
    wchar_t argW[512];
    MultiByteToWideChar(CP_UTF8, 0, argv[i], -1, argW, 512);

    int arg_len = _snwprintf(&szCmdLine[written], remainingSpace, L"\"%s\" ", argW);
    if (arg_len < 0) {
      printf("Error: Command line too long when adding arguments\n");
      return FALSE;
    }
    written += arg_len;
    remainingSpace -= arg_len;
  }

  // 添加 --once 标记，防止重复提权
  int once_len = _snwprintf(&szCmdLine[written], remainingSpace, L"--once ");
  if (once_len < 0) {
    printf("Error: Command line too long when adding --once\n");
    return FALSE;
  }
  written += once_len;
  remainingSpace -= once_len;

   // 初始化SHELLEXECUTEINFO结构
  SHELLEXECUTEINFOW sei = {0};
  sei.cbSize = sizeof(SHELLEXECUTEINFOW);
  sei.lpVerb = L"runas"; // 请求提升权限
  sei.lpFile = szPath;
  sei.lpParameters = szCmdLine + wcslen(szPath) + 3; // 跳过程序路径部分
  sei.hwnd = NULL;
  sei.nShow = SW_NORMAL;

  // 尝试以管理员权限运行
  if (!ShellExecuteExW(&sei)) {
    DWORD dwError = GetLastError();
    if (dwError == ERROR_CANCELLED) {
      // 用户拒绝了UAC提示
      printf("用户拒绝了权限提升请求\n");
    } else {
      printf("权限提升失败，错误代码: %lu\n", dwError);
    }
    return FALSE;
  }

  // 权限提升成功，新进程已在后台启动
  printf("管理员权限获取成功，任务正在后台执行...\n");
  printf("新进程已启动，原始进程将退出\n");

  return TRUE;
}

void cmd_notify(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd notify --title=title --message=message [--icon=info|warning|error] [--timeout=1-60]\n");
      return;
    }
  }

  // 使用新的参数解析框架
  ParamDefinition param_defs[] = {{"title", NULL, TRUE, FALSE},
                                  {"message", NULL, TRUE, FALSE},
                                  {"icon", NULL, FALSE, FALSE},
                                  {"timeout", NULL, FALSE, FALSE}};

  ParamContext *context = create_param_context(param_defs, 4);
  if (!context) {
    printf("Error: Failed to create parameter context\n");
    return;
  }

  // 解析参数
  parse_parameters(context, argc, argv, 2);
  if (context->parse_error) {
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

  // 检查必填参数
  if (!check_required_params(context)) {
    g_cmd_rc = 1;
    free_param_context(context);
    return;
  }

  // 获取参数值
  const char *title = get_param_value(context, "title");
  const char *message = get_param_value(context, "message");
  const char *iconType_str = get_param_value(context, "icon");
  char iconType[20] = "info"; // 默认图标
  if (iconType_str) {
    strncpy(iconType, iconType_str, sizeof(iconType) - 1);
    iconType[sizeof(iconType) - 1] = '\0';
  }

  int timeout = get_param_int_value(context, "timeout", 5);
  // 确保timeout在合理范围内
  if (timeout < 1)
    timeout = 1;
  if (timeout > 60)
    timeout = 60;

  printf("Displaying notification: %s\n", title);

  // 检查Windows版本以确定使用哪种通知方法
  DWORD dwMajorVersion = 0, dwMinorVersion = 0;
  GetWindowsVersionSafe(&dwMajorVersion, &dwMinorVersion);

  BOOL isWindowsXP = (dwMajorVersion == 5 &&
                      dwMinorVersion == 1); // Windows XP是5.1版本

  // 为Unicode转换分配内存
  // H4修复：WinMain已将参数转为UTF-8，此处必须用CP_UTF8解码（CP_ACP在GBK系统上会乱码）
  int title_len = MultiByteToWideChar(CP_UTF8, 0, title, -1, NULL, 0);
  int message_len = MultiByteToWideChar(CP_UTF8, 0, message, -1, NULL, 0);

  // 检查转换是否成功
  if (title_len <= 0 || message_len <= 0) {
    printf("Error: Failed to convert text to Unicode\n");
    free_param_context(context);
    return;
  }

  WCHAR *wtitle = (WCHAR *)malloc(title_len * sizeof(WCHAR));
  WCHAR *wmessage = (WCHAR *)malloc(message_len * sizeof(WCHAR));

  // 检查内存分配是否成功
  if (!wtitle || !wmessage) {
    printf("Error: Memory allocation failed\n");
    if (wtitle) free(wtitle);
    if (wmessage) free(wmessage);
    free_param_context(context);
    return;
  }

  // 转换为宽字符
  MultiByteToWideChar(CP_UTF8, 0, title, -1, wtitle, title_len);
  MultiByteToWideChar(CP_UTF8, 0, message, -1, wmessage, message_len);

  if (isWindowsXP) {
    // Windows XP兼容实现 - 使用MessageBox
    printf("Using Windows XP compatible mode\n");

    // 确定消息框类型
    UINT mbType = MB_OK | MB_TOPMOST;
    if (strcmp(iconType, "warning") == 0) {
      mbType |= MB_ICONWARNING;
    } else if (strcmp(iconType, "error") == 0) {
      mbType |= MB_ICONERROR;
    } else {
      mbType |= MB_ICONINFORMATION;
    }

    // 显示消息框 - 使用Unicode版本
    MessageBoxW(NULL, wmessage, wtitle, mbType);

    // 注意：在XP系统上，MessageBox是模态的，无法实现超时自动关闭
    // 用户需要手动点击确定按钮
    printf("Note: On Windows XP, the notification requires user interaction to "
           "close\n");
  } else {
    // Windows 7/10/11实现 - 使用Shell_NotifyIcon
    printf("Using modern Windows notification\n");

    // 注册窗口类 - 使用Unicode版本
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"NotifySPCMDWindowClass_v1";
    wc.hIcon = LoadIconA(GetModuleHandle(NULL), MAKEINTRESOURCEA(IDI_ICON1));

    if (RegisterClassW(&wc)) {
      // 创建隐藏窗口 - 使用Unicode版本
      HWND hwnd =
          CreateWindowExW(0, L"NotifySPCMDWindowClass_v1", L"NotifyWindow", 0, 0, 0, 0,
                          0, NULL, NULL, GetModuleHandle(NULL), NULL);

      if (hwnd) {
        // 初始化NOTIFYICONDATA结构 - 使用Unicode版本
        NOTIFYICONDATAW nid = {0};
        nid.cbSize = sizeof(NOTIFYICONDATAW);
        nid.hWnd = hwnd;
        nid.uID = 1;
        nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        nid.uCallbackMessage = WM_USER + 1;

        // 设置图标
        if (strcmp(iconType, "warning") == 0) {
          nid.hIcon = LoadIcon(NULL, IDI_WARNING);
        } else if (strcmp(iconType, "error") == 0) {
          nid.hIcon = LoadIcon(NULL, IDI_ERROR);
        } else {
          nid.hIcon = LoadIcon(NULL, IDI_INFORMATION);
        }

        // 设置提示文本 - 使用宽字符
        wcsncpy(nid.szTip, wtitle, ARRAYSIZE(nid.szTip) - 1);
        nid.szTip[ARRAYSIZE(nid.szTip) - 1] = L'\0';

        // 添加通知图标 - 使用Unicode版本
        Shell_NotifyIconW(NIM_ADD, &nid);

        // 更新通知内容
        nid.uFlags = NIF_INFO;
        wcsncpy(nid.szInfoTitle, wtitle, ARRAYSIZE(nid.szInfoTitle) - 1);
        nid.szInfoTitle[ARRAYSIZE(nid.szInfoTitle) - 1] = L'\0';
        wcsncpy(nid.szInfo, wmessage, ARRAYSIZE(nid.szInfo) - 1);
        nid.szInfo[ARRAYSIZE(nid.szInfo) - 1] = L'\0';

        // 设置信息标志
        if (strcmp(iconType, "warning") == 0) {
          nid.dwInfoFlags = NIIF_WARNING;
        } else if (strcmp(iconType, "error") == 0) {
          nid.dwInfoFlags = NIIF_ERROR;
        } else {
          nid.dwInfoFlags = NIIF_INFO;
        }

        // 显示通知 - 使用Unicode版本
        Shell_NotifyIconW(NIM_MODIFY, &nid);

        // 等待指定时间
        Sleep(timeout * 1000);

        // 删除通知图标 - 使用Unicode版本
        Shell_NotifyIconW(NIM_DELETE, &nid);

        // 销毁窗口
        DestroyWindow(hwnd);
      }

      // 注销窗口类 - 使用Unicode版本
      UnregisterClassW(L"NotifySPCMDWindowClass_v1", GetModuleHandle(NULL));
    } else {
      // 如果无法注册窗口类，回退到MessageBox
      printf("Falling back to MessageBox\n");
      UINT mbType = MB_OK | MB_TOPMOST;
      if (strcmp(iconType, "warning") == 0) {
        mbType |= MB_ICONWARNING;
      } else if (strcmp(iconType, "error") == 0) {
        mbType |= MB_ICONERROR;
      } else {
        mbType |= MB_ICONINFORMATION;
      }
      // 使用Unicode版本
      MessageBoxW(NULL, wmessage, wtitle, mbType);
    }
  }

  // 释放分配的内存
  free(wtitle);
  free(wmessage);
  // 释放参数上下文
  free_param_context(context);
}

// INI文件处理的回调函数
struct IniEntry {
  char section[256];
  char name[256];
  char value[256];
  struct IniEntry *next;
};

struct IniData {
  struct IniEntry *head;
  struct IniEntry *tail;
};

// INI解析回调函数
static int config_ini_handler(void *user, const char *section, const char *name,
                              const char *value) {
  struct IniData *data = (struct IniData *)user;
  struct IniEntry *entry = (struct IniEntry *)malloc(sizeof(struct IniEntry));

  if (!entry)
    return 0;

  memset(entry, 0, sizeof(struct IniEntry));
  strncpy(entry->section, section, sizeof(entry->section) - 1);
  entry->section[sizeof(entry->section) - 1] = '\0';

  strncpy(entry->name, name, sizeof(entry->name) - 1);
  entry->name[sizeof(entry->name) - 1] = '\0';

  if (value) {
    strncpy(entry->value, value, sizeof(entry->value) - 1);
    entry->value[sizeof(entry->value) - 1] = '\0';
  }

  entry->next = NULL;

  if (data->tail) {
    data->tail->next = entry;
  } else {
    data->head = entry;
  }
  data->tail = entry;

  return 1;
}

// 释放INI数据
void free_ini_data(struct IniData *data) {
  struct IniEntry *entry = data->head;
  while (entry) {
    struct IniEntry *next = entry->next;
    free(entry);
    entry = next;
  }
  data->head = NULL;
  data->tail = NULL;
}

// 查找INI条目
struct IniEntry *find_ini_entry(struct IniData *data, const char *section,
                                const char *name) {
  if (!data || !section || !name) {
    return NULL;
  }
  struct IniEntry *entry = data->head;
  while (entry) {
    if (strcmp(entry->section, section) == 0 &&
        strcmp(entry->name, name) == 0) {
      return entry;
    }
    entry = entry->next;
  }
  return NULL;
}

// 显示所有INI条目
void display_ini_data(struct IniData *data) {
  struct IniEntry *entry = data->head;
  while (entry) {
    printf("[%s] %s = %s\n", entry->section, entry->name, entry->value);
    entry = entry->next;
  }
}

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} StrBuf;

static BOOL sb_append(StrBuf *sb, const char *s, size_t n) {
  if (sb->len + n + 1 > sb->cap) {
    size_t new_cap = sb->cap ? sb->cap : 1024;
    while (new_cap < sb->len + n + 1)
      new_cap *= 2;
    char *p = (char *)realloc(sb->data, new_cap);
    if (!p)
      return FALSE;
    sb->data = p;
    sb->cap = new_cap;
  }
  memcpy(sb->data + sb->len, s, n);
  sb->len += n;
  sb->data[sb->len] = '\0';
  return TRUE;
}

static const char *trim_span(const char *s, size_t len, size_t *out_len) {
  while (len > 0 && isspace((unsigned char)*s)) {
    s++;
    len--;
  }
  while (len > 0 && isspace((unsigned char)s[len - 1]))
    len--;
  *out_len = len;
  return s;
}

// 解析 INI 行：返回 section 行或 key=value 行的信息
// 返回值：1=section 行，2=key=value 行，0=其他
static int ini_classify_line(const char *line, size_t len,
                             const char **sec, size_t *sec_len,
                             const char **key, size_t *key_len) {
  size_t tlen = 0;
  const char *t = trim_span(line, len, &tlen);
  if (tlen == 0 || *t == ';' || *t == '#')
    return 0;
  if (*t == '[') {
    const char *end = memchr(t + 1, ']', tlen - 1);
    if (!end)
      return 0;
    *sec = trim_span(t + 1, (size_t)(end - (t + 1)), sec_len);
    return 1;
  }
  const char *eq = memchr(t, '=', tlen);
  const char *colon = memchr(t, ':', tlen);
  if (colon && (!eq || colon < eq))
    eq = colon;
  if (!eq)
    return 0;
  *key = trim_span(t, (size_t)(eq - t), key_len);
  return 2;
}

// 按行编辑 INI：仅新增/更新/删除匹配 section+key 的行，
// 保留注释、空行、无法解析的行与原始换行风格。
// do_delete=TRUE 删除，FALSE 更新或新增；out_found 返回是否找到目标 key。
static BOOL ini_edit_utf8(const char *filePath, const char *section,
                          const char *key, const char *value, BOOL do_delete,
                          BOOL *out_found) {
  if (out_found)
    *out_found = FALSE;

  size_t len = 0;
  BOOL had_bom = FALSE;
  char *content = read_file_utf8(filePath, &len, &had_bom);
  BOOL file_exists = (content != NULL);
  if (!file_exists) {
    if (do_delete)
      return FALSE;
    content = (char *)_strdup("");
    if (!content)
      return FALSE;
    len = 0;
    had_bom = TRUE; // 新建文件沿用原有 UTF-8 BOM 约定
  }

  size_t start_off = (file_exists && had_bom) ? 3 : 0;
  // 检测换行风格
  const char *nl = "\r\n";
  const char *first_nl = (const char *)memchr(content + start_off, '\n',
                                              len - start_off);
  if (first_nl && first_nl > content + start_off && first_nl[-1] != '\r')
    nl = "\n";
  if (!first_nl && len == 0)
    nl = "\r\n";

  char sec_buf[256] = {0};
  BOOL sec_found = (section[0] == '\0');
  size_t insert_after = start_off; // 目标 section 的最后一个内容行结束偏移
  BOOL insert_after_valid = FALSE;
  if (section[0] == '\0')
    insert_after = start_off;

  StrBuf out = {0};
  if (!sb_append(&out, had_bom ? "\xEF\xBB\xBF" : "", had_bom ? 3 : 0)) {
    free(content);
    return FALSE;
  }

  BOOL found = FALSE;
  size_t pos = start_off;
  while (pos < len) {
    const char *line = content + pos;
    const char *nlpos = (const char *)memchr(line, '\n', len - pos);
    size_t line_total = nlpos ? (size_t)(nlpos - line) + 1 : len - pos;
    size_t line_body = line_total;
    if (nlpos) {
      line_body--;
      if (line_body > 0 && line[line_body - 1] == '\r')
        line_body--;
    }

    const char *sec = NULL, *k = NULL;
    size_t sec_l = 0, k_l = 0;
    int cls = ini_classify_line(line, line_body, &sec, &sec_l, &k, &k_l);
    if (cls == 1) {
      if (sec_l < sizeof(sec_buf)) {
        memcpy(sec_buf, sec, sec_l);
        sec_buf[sec_l] = '\0';
        if (strcmp(sec_buf, section) == 0) {
          sec_found = TRUE;
          insert_after = pos + line_total;
          insert_after_valid = TRUE;
        }
      }
      if (!sb_append(&out, line, line_total)) {
        free(content);
        free(out.data);
        return FALSE;
      }
    } else if (cls == 2 && strcmp(sec_buf, section) == 0 &&
               k_l == strlen(key) && memcmp(k, key, k_l) == 0) {
      found = TRUE;
      if (!do_delete) {
        // 保留行首缩进：原样写回 key = value
        if (!sb_append(&out, k, k_l) || !sb_append(&out, " = ", 3) ||
            !sb_append(&out, value, strlen(value)) ||
            !sb_append(&out, nl, strlen(nl))) {
          free(content);
          free(out.data);
          return FALSE;
        }
      }
      // 删除时跳过该行（连同其换行）
    } else {
      if (!sb_append(&out, line, line_total)) {
        free(content);
        free(out.data);
        return FALSE;
      }
      // 当前 section 内任意行之后都可作为新增插入点
      if (strcmp(sec_buf, section) == 0) {
        insert_after = pos + line_total;
        insert_after_valid = TRUE;
      }
    }
    pos += line_total;
  }

  BOOL modified = found ||
                  (!do_delete && !found);
  if (!do_delete && !found) {
    // 生成要插入的文本
    StrBuf ins = {0};
    if (!sec_found) {
      if (!sb_append(&ins, "[", 1) || !sb_append(&ins, section, strlen(section)) ||
          !sb_append(&ins, "]", 1) || !sb_append(&ins, nl, strlen(nl))) {
        free(content);
        free(out.data);
        free(ins.data);
        return FALSE;
      }
    }
    if (!sb_append(&ins, key, strlen(key)) || !sb_append(&ins, " = ", 3) ||
        !sb_append(&ins, value, strlen(value)) ||
        !sb_append(&ins, nl, strlen(nl))) {
      free(content);
      free(out.data);
      free(ins.data);
      return FALSE;
    }

    if (section[0] == '\0') {
      // 无节区键插入到文件开头（BOM 之后）
      StrBuf final = {0};
      if (!sb_append(&final, out.data, start_off) ||
          !sb_append(&final, ins.data, ins.len) ||
          !sb_append(&final, out.data + start_off, out.len - start_off)) {
        free(content);
        free(out.data);
        free(ins.data);
        free(final.data);
        return FALSE;
      }
      free(out.data);
      out = final;
    } else if (insert_after_valid) {
      size_t cut = insert_after;
      StrBuf final = {0};
      if (!sb_append(&final, out.data, cut) ||
          !sb_append(&final, ins.data, ins.len) ||
          !sb_append(&final, out.data + cut, out.len - cut)) {
        free(content);
        free(out.data);
        free(ins.data);
        free(final.data);
        return FALSE;
      }
      free(out.data);
      out = final;
    } else {
      // 节区不存在：追加到文件末尾
      if (!sb_append(&out, ins.data, ins.len)) {
        free(content);
        free(out.data);
        free(ins.data);
        return FALSE;
      }
    }
    free(ins.data);
  }

  free(content);
  if (out_found)
    *out_found = found;
  if (!modified) {
    free(out.data);
    return TRUE;
  }
  // out 已按 had_bom 带 BOM，写入时不再重复写
  BOOL ok = write_file_utf8(filePath, out.data, out.len, FALSE);
  free(out.data);
  return ok;
}

void cmd_config(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd config --file=path [--action=get|set|del] [--section=section] [--key=key] [--value=value]\n");
      return;
    }
  }

  // Parse parameters
  char filePath[MAX_PATH] = {0};
  char action[20] = "get"; // default action
  char section[256] = {0};
  char key[256] = {0};
  char value[256] = {0};

  BOOL hasFile = FALSE;
  BOOL hasSection = FALSE;
  BOOL hasKey = FALSE;
  BOOL hasValue = FALSE;

  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--file=", 7) == 0) {
      strncpy(filePath, argv[i] + 7, MAX_PATH - 1);
      filePath[MAX_PATH - 1] = '\0';
      hasFile = TRUE;
    } else if (strncmp(argv[i], "--action=", 9) == 0) {
      strncpy(action, argv[i] + 9, sizeof(action) - 1);
      action[sizeof(action) - 1] = '\0';
    } else if (strncmp(argv[i], "--section=", 10) == 0) {
      strncpy(section, argv[i] + 10, sizeof(section) - 1);
      section[sizeof(section) - 1] = '\0';
      hasSection = TRUE;
    } else if (strncmp(argv[i], "--key=", 6) == 0) {
      strncpy(key, argv[i] + 6, sizeof(key) - 1);
      key[sizeof(key) - 1] = '\0';
      hasKey = TRUE;
    } else if (strncmp(argv[i], "--value=", 8) == 0) {
      strncpy(value, argv[i] + 8, sizeof(value) - 1);
      value[sizeof(value) - 1] = '\0';
      hasValue = TRUE;
    } else if (strcmp(argv[i], "--once") == 0) {
      // 提权标记，由 ElevatePrivileges 追加
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // Check required parameters
  if (!hasFile || filePath[0] == '\0') {
    printf("Error: File path must be specified\n");
    g_cmd_rc = 1;
    return;
  }
  if (strlen(section) >= sizeof(section) - 1 ||
      strlen(key) >= sizeof(key) - 1 || strlen(value) >= sizeof(value) - 1) {
    printf("Error: Section/key/value too long (max 255 bytes each)\n");
    g_cmd_rc = 1;
    return;
  }

  printf("Config file: %s\n", filePath);
  printf("Action: %s\n", action);

  if (strcmp(action, "get") == 0) {
    // 获取单个配置项
    if (!hasSection || !hasKey) {
      printf("Error: Section and key must be specified for get action\n");
      g_cmd_rc = 1;
      return;
    }

    size_t contentLen = 0;
    char *content = read_file_utf8(filePath, &contentLen, NULL);
    if (!content) {
      printf("Error: Unable to open file %s\n", filePath);
      g_cmd_rc = 1;
      return;
    }

    struct IniData data = {0};
    int result = ini_parse_string(content, config_ini_handler, &data);
    if (result == 0) {
      struct IniEntry *entry = find_ini_entry(&data, section, key);
      if (entry) {
        printf("%s\n", entry->value);
      } else {
        printf("Error: Entry not found\n");
        g_cmd_rc = 1;
      }
    } else {
      printf("Error: Parse error on line %d\n", result);
      g_cmd_rc = 1;
    }
    free_ini_data(&data);
    free(content);
  } else if (strcmp(action, "set") == 0) {
    // 写入INI文件 - 尝试写入系统目录需要管理员权限
    if (!hasSection || !hasKey || !hasValue) {
      printf("Error: Section, key, and value must be specified for write "
             "action\n");
      g_cmd_rc = 1;
      return;
    }

    // 检查是否需要管理员权限（写入系统配置）
    // L3修复：要求目录分隔符，避免"C:\Windows\System32xxx"前缀误判触发多余UAC
    char systemDir[MAX_PATH];
    if (GetSystemDirectoryA(systemDir, MAX_PATH) > 0) {
      size_t sysDirLen = strlen(systemDir);
      if (_strnicmp(filePath, systemDir, sysDirLen) == 0 &&
          filePath[sysDirLen] == '\\') {
        // 目标是系统目录，需要管理员权限
        // 检查是否已经尝试过提权（防止无限循环）
        BOOL alreadyElevated = FALSE;
        for (int i = 2; i < argc; i++) {
          if (strcmp(argv[i], "--once") == 0) {
            alreadyElevated = TRUE;
            break;
          }
        }
        if (!IsRunAsAdmin() && !alreadyElevated) {
          printf("写入系统配置文件需要管理员权限，正在请求权限提升...\n");
          if (ElevatePrivileges(argc, argv)) {
            return;
          } else {
            printf("权限提升失败，将尝试直接写入...\n");
          }
        }
      }
    }

    printf("Writing: [%s] %s = %s\n", section, key, value);

    BOOL found = FALSE;
    if (!ini_edit_utf8(filePath, section, key, value, FALSE, &found)) {
      printf("Error: Unable to write to file %s\n", filePath);
      g_cmd_rc = 1;
    } else {
      printf(found ? "Updated existing entry\n" : "Added new entry\n");
      printf("Configuration saved successfully\n");
    }
  } else if (strcmp(action, "del") == 0) {
    // 删除INI条目
    if (!hasSection || !hasKey) {
      printf("Error: Section and key must be specified for delete action\n");
      g_cmd_rc = 1;
      return;
    }

    // 检查是否需要管理员权限（删除系统配置）
    // L3修复：要求目录分隔符，避免"C:\Windows\System32xxx"前缀误判触发多余UAC
    char systemDir2[MAX_PATH];
    if (GetSystemDirectoryA(systemDir2, MAX_PATH) > 0) {
      size_t sysDirLen2 = strlen(systemDir2);
      if (_strnicmp(filePath, systemDir2, sysDirLen2) == 0 &&
          filePath[sysDirLen2] == '\\') {
        // 目标是系统目录，需要管理员权限
        // 检查是否已经尝试过提权（防止无限循环）
        BOOL alreadyElevated = FALSE;
        for (int i = 2; i < argc; i++) {
          if (strcmp(argv[i], "--once") == 0) {
            alreadyElevated = TRUE;
            break;
          }
        }
        if (!IsRunAsAdmin() && !alreadyElevated) {
          printf("删除系统配置文件需要管理员权限，正在请求权限提升...\n");
          if (ElevatePrivileges(argc, argv)) {
            return;
          } else {
            printf("权限提升失败，将尝试直接删除...\n");
          }
        }
      }
    }

    printf("Deleting: [%s] %s\n", section, key);

    BOOL found = FALSE;
    if (!ini_edit_utf8(filePath, section, key, "", TRUE, &found)) {
      printf("Error: File %s does not exist or cannot be written\n", filePath);
      g_cmd_rc = 1;
    } else if (!found) {
      printf("Entry not found\n");
    } else {
      printf("Entry deleted successfully\n");
      printf("Configuration saved successfully\n");
    }
  } else {
    printf("Error: Unknown action '%s'. Use get, set, or del\n", action);
    g_cmd_rc = 1;
  }
}

int cmd_process(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd process [--action=run|check|kill] [--exec=command] [--name=process_name] [--keyword=keyword] [--pid=process_id] [--workdir=dir]\n");
      printf("check finds process returns exit code 0, not found returns 1; --keyword is only for check\n");
      return 0;
    }
  }

  // Parse parameters
  char action[20] = "check"; // default action
  char processName[MAX_PATH] = {0};
  char keyword[MAX_PATH] = {0};
  DWORD processId = 0;
  BOOL hasPid = FALSE;
  BOOL pidInvalid = FALSE;

  // Parameters for run action
  char workingFolder[MAX_PATH] = {0};
  char commandLine[MAX_PATH * 2] = {0};

  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--action=", 9) == 0) {
      strncpy(action, argv[i] + 9, sizeof(action) - 1);
      action[sizeof(action) - 1] = '\0';
    } else if (strncmp(argv[i], "--name=", 7) == 0) {
      strncpy(processName, argv[i] + 7, MAX_PATH - 1);
      processName[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--keyword=", 10) == 0) {
      strncpy(keyword, argv[i] + 10, MAX_PATH - 1);
      keyword[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--pid=", 6) == 0) {
      hasPid = TRUE;
      // 严格校验：仅接受正整数，非法值直接报错（不再钳制为1）
      const char *pidStr = argv[i] + 6;
      if (!pidStr[0]) {
        pidInvalid = TRUE;
      } else {
        char *end = NULL;
        errno = 0;
        unsigned long v = strtoul(pidStr, &end, 10);
        if (errno != 0 || end == pidStr || *end != '\0' || v == 0 ||
            v > 2147483647UL) {
          pidInvalid = TRUE;
        } else {
          processId = (DWORD)v;
        }
      }
    } else if (strncmp(argv[i], "--workdir=", 10) == 0) {
      strncpy(workingFolder, argv[i] + 10, MAX_PATH - 1);
      workingFolder[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--exec=", 7) == 0) {
      strncpy(commandLine, argv[i] + 7, sizeof(commandLine) - 1);
      commandLine[sizeof(commandLine) - 1] = '\0';
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      return 1;
    }
  }

  if (hasPid && pidInvalid) {
    printf("Error: invalid --pid, expected a positive integer\n");
    return 1;
  }

  // Validate parameters
  if (strcmp(action, "run") == 0) {
    // Run action specific validation
    if (strlen(commandLine) == 0) {
      printf("Error: --exec parameter is required for run action\n");
      return 1;
    }

    // Run the application with specified working folder
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);

    ZeroMemory(&pi, sizeof(pi));

    WCHAR *commandLineW = u8_to_w(commandLine);
    WCHAR *workDirW = workingFolder[0] ? u8_to_w(workingFolder) : NULL;
    if (!commandLineW || (workingFolder[0] && !workDirW)) {
      printf("Error: Failed to convert parameters to Unicode\n");
      free(commandLineW);
      free(workDirW);
      return 1;
    }

    // Start the application
    // H3修复：--workdir未指定时必须传NULL（空字符串是非法目录，导致启动必败）
    if (CreateProcessW(NULL, commandLineW, NULL, NULL, FALSE, 0, NULL,
                       workDirW, &si, &pi)) {
      printf("Application '%s' started successfully in folder '%s'\n",
             commandLine, workingFolder);
      CloseHandle(pi.hProcess);
      CloseHandle(pi.hThread);
      free(commandLineW);
      free(workDirW);
      return 0;
    } else {
      printf("Error: Failed to start application '%s' in folder '%s'\n",
             commandLine, workingFolder);
      printf("Error code: %lu\n", GetLastError());
      free(commandLineW);
      free(workDirW);
      return 1;
    }
  } else if (strlen(processName) == 0 && strlen(keyword) == 0 && processId == 0) {
    printf("Error: Either process name, keyword, or PID must be specified\n");
    return 1;
  } else if (strcmp(action, "check") == 0) {
    // Check if process exists
    if (processId > 0) {
      // Check by PID
      HANDLE hProcess =
          OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, processId);
      if (hProcess != NULL) {
        // OpenProcess 对已退出但仍被句柄引用的进程对象也可能成功，
        // 需用退出码确认是否仍在运行（STILL_ACTIVE）
        DWORD exitCode = 0;
        BOOL gotExit = GetExitCodeProcess(hProcess, &exitCode);
        CloseHandle(hProcess);
        if (gotExit && exitCode != STILL_ACTIVE) {
          printf("Process with PID %lu does not exist\n", processId);
          return 1;
        }
        printf("Process with PID %lu exists\n", processId);
        return 0; // Process exists
      } else {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED) {
          // 进程存在但当前权限无法打开（如 SYSTEM 进程）
          printf("Process with PID %lu exists (access denied)\n", processId);
          return 0;
        }
        printf("Process with PID %lu does not exist\n", processId);
        return 1; // Process does not exist
      }
    } else if (strlen(keyword) > 0) {
      // Check by keyword
      DWORD foundPid = 0;
      int processCount = find_process_by_keyword(keyword, &foundPid);
      if (processCount > 0) {
        printf("Found %d process(es) matching keyword '%s' (first PID: %lu)\n",
               processCount, keyword, foundPid);
      } else {
        printf("No process matching keyword '%s' found\n", keyword);
      }
      return processCount > 0 ? 0 : 1;
    } else {
      // Check by name
      DWORD foundPid = 0;
      int processCount = find_process_by_name(processName, &foundPid);
      if (processCount > 0) {
        printf("Found %d process(es) with name '%s' (first PID: %lu)\n",
               processCount, processName, foundPid);
      } else {
        printf("No process with name '%s' found\n", processName);
      }
      return processCount > 0 ? 0 : 1;
    }
  } else if (strcmp(action, "kill") == 0) {
    // Kill process
    if (processId > 0) {
      // Kill by PID
      printf("Killing process with PID: %lu\n", processId);
      HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, processId);
      if (hProcess != NULL) {
        if (TerminateProcess(hProcess, 0)) {
          printf("Process terminated successfully\n");
          CloseHandle(hProcess);
          return 0;
        } else {
          printf("Error: Failed to terminate process (Error code: %lu)\n",
                 GetLastError());
          CloseHandle(hProcess);
          return 1;
        }
      } else {
        printf("Error: Failed to open process (Error code: %lu)\n",
               GetLastError());
        return 1;
      }
    } else if (strlen(keyword) > 0) {
      // Kill by keyword is not allowed for safety reasons
      printf("Error: --keyword is not allowed with --action=kill. Use --name for exact match instead.\n");
      return 1;
    } else {
      // Kill by name
      printf("Killing process with name: %s\n", processName);

      if (kill_process_by_name(processName)) {
        return 0;
      } else {
        printf("Process '%s' not found\n", processName);
        return 1;
      }
    }
  } else {
    printf("Error: Unknown action '%s'\n", action);

    return 1;
  }

  // Default return value (should never reach here due to the logic above)
  return 1;
}

// 通用进程查找函数（进程名按 UTF-8 传入，内部用 W API 比较以支持中文进程名）
int find_process_by_name(const char *processName, DWORD *processId) {
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  int count = 0;
  DWORD firstProcessId = 0;
  BOOL foundFirst = FALSE;
  WCHAR *nameW = u8_to_w(processName);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        if (nameW && _wcsicmp(pe32.szExeFile, nameW) == 0) {
          count++;
          // 记录第一个找到的进程ID
          if (!foundFirst) {
            firstProcessId = pe32.th32ProcessID;
            foundFirst = TRUE;
          }
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  }

  free(nameW);

  // 如果提供了processId指针且至少找到了一个进程，返回第一个进程的ID
  if (processId != NULL && foundFirst) {
    *processId = firstProcessId;
  }

  // 返回找到的进程数量
  return count;
}

// 通过关键字模糊查找进程（子串匹配，大小写不敏感）
int find_process_by_keyword(const char *keyword, DWORD *processId) {
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  int count = 0;
  DWORD firstProcessId = 0;
  BOOL foundFirst = FALSE;
  WCHAR *keywordW = u8_to_w(keyword);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        if (keywordW && StrStrIW(pe32.szExeFile, keywordW) != NULL) {
          count++;
          if (!foundFirst) {
            firstProcessId = pe32.th32ProcessID;
            foundFirst = TRUE;
          }
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  }

  free(keywordW);

  if (processId != NULL && foundFirst) {
    *processId = firstProcessId;
  }

  return count;
}

// 通过可执行文件名获取所有进程ID
ProcessIdList *get_pids_by_exe_name(const char *exeName) {
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  ProcessIdList *pidList = (ProcessIdList *)malloc(sizeof(ProcessIdList));

  if (pidList == NULL) {
    return NULL;
  }

  // 初始化列表
  pidList->count = 0;
  pidList->capacity = 10; // 初始容量
  pidList->pids = (DWORD *)malloc(sizeof(DWORD) * pidList->capacity);
  if (!pidList->pids) {
    free(pidList);
    if (hSnapshot != INVALID_HANDLE_VALUE) {
      CloseHandle(hSnapshot);
    }
    return NULL;
  }

  WCHAR *exeNameW = u8_to_w(exeName);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        if (exeNameW && _wcsicmp(pe32.szExeFile, exeNameW) == 0) {
          // 如果需要扩展容量
          if (pidList->count >= pidList->capacity) {
            pidList->capacity *= 2;
            DWORD *newPids = (DWORD *)realloc(
                pidList->pids, sizeof(DWORD) * pidList->capacity);
            if (newPids == NULL) {
              // 内存重新分配失败，清理并返回NULL
              free(pidList->pids);
              free(pidList);
              free(exeNameW);
              CloseHandle(hSnapshot);
              return NULL;
            }
            pidList->pids = newPids;
          }

          // 添加PID到列表
          pidList->pids[pidList->count] = pe32.th32ProcessID;
          pidList->count++;
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  } else {
    // 修复：快照失败时明确报错，避免被调用方的"No process found"误导
    printf("Error: Unable to create process snapshot (error=%lu)\n",
           GetLastError());
  }

  free(exeNameW);
  return pidList;
}

// 通用进程终止函数
BOOL kill_process_by_name(const char *processName) {
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  BOOL found = FALSE;
  WCHAR *nameW = u8_to_w(processName);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        if (nameW && _wcsicmp(pe32.szExeFile, nameW) == 0) {
          // 找到匹配的进程，杀掉它
          HANDLE hProcess =
              OpenProcess(PROCESS_TERMINATE, FALSE, pe32.th32ProcessID);
          if (hProcess != NULL) {
            if (TerminateProcess(hProcess, 0)) {
              printf("Process '%s' with PID %lu terminated successfully\n",
                     processName, pe32.th32ProcessID);
              found = TRUE;
            } else {
              printf("Error: Unable to terminate process '%s' with PID %lu\n",
                     processName, pe32.th32ProcessID);
            }
            CloseHandle(hProcess);
          } else {
            printf("Error: Unable to open process '%s' with PID %lu\n",
                   processName, pe32.th32ProcessID);
          }
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  } else {
    printf("Error: Unable to create process snapshot\n");
  }

  free(nameW);
  return found;
}

// 通过关键字模糊查找并终止进程
// 释放进程ID列表
void free_pid_list(ProcessIdList *pidList) {
  if (pidList) {
    if (pidList->pids) {
      free(pidList->pids);
    }
    free(pidList);
  }
}

// 托盘图标相关的常量定义
#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_APP_ICON 1001
#define ID_TRAY_EXIT 1002
#define ID_TRAY_ABOUT 1003

// 菜单命令结构
typedef struct {
  char name[128];    // 菜单项名称
  char command[256]; // 菜单项对应的命令
} MenuCommand;

// M1修复：直接遍历argv解析--menu参数，支持多次出现
// （旧实现经参数框架解析，同名参数被覆盖，多次--menu只保留最后一个且有内存泄漏）
static void parse_menu_args(int argc, char *argv[], MenuCommand **out_commands,
                            int *out_count) {
  *out_commands = NULL;
  *out_count = 0;

  // 统计合法的--menu出现次数（必须包含逗号分隔的name,command）
  int count = 0;
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--menu=", 7) == 0) {
      if (strchr(argv[i] + 7, ',') != NULL) {
        count++;
      } else {
        // L10修复：格式错误时明确告警，不再静默丢弃
        printf("Warning: --menu ignored, expected format \"name,command\": %s\n",
               argv[i] + 7);
      }
    }
  }
  if (count <= 0)
    return;

  MenuCommand *menus = (MenuCommand *)malloc(sizeof(MenuCommand) * count);
  if (!menus)
    return;

  int current_index = 0;
  for (int i = 2; i < argc && current_index < count; i++) {
    if (strncmp(argv[i], "--menu=", 7) != 0)
      continue;
    char *menu_value = argv[i] + 7;
    char *comma_pos = strchr(menu_value, ',');
    if (!comma_pos)
      continue; // 统计阶段已保证含逗号，此处为兜底
    // 分离菜单项名称和命令
    size_t name_len = (size_t)(comma_pos - menu_value);
    if (name_len > sizeof(menus[current_index].name) - 1)
      name_len = sizeof(menus[current_index].name) - 1;
    strncpy(menus[current_index].name, menu_value, name_len);
    menus[current_index].name[name_len] = '\0';
    strncpy(menus[current_index].command, comma_pos + 1,
            sizeof(menus[current_index].command) - 1);
    menus[current_index]
        .command[sizeof(menus[current_index].command) - 1] = '\0';
    current_index++;
  }

  if (current_index == 0) {
    free(menus);
    return;
  }
  *out_commands = menus;
  *out_count = current_index;
}

// 托盘图标数据结构
typedef struct {
  HWND hwnd;
  HMENU hMenu;
  NOTIFYICONDATA nid;
  char process_name[MAX_PATH]; // 增加大小以支持完整路径
  char icon_path[MAX_PATH];    // 增加大小以支持完整路径
  BOOL process_running;
  HICON hIcon;                // 存储加载的图标
  MenuCommand *menu_commands; // 存储菜单命令的数组
  int menu_command_count;     // 菜单命令的数量
} TrayIconData;

// 浮动图标相关的常量定义
#define WM_FLOATING_ICON (WM_USER + 2)
#define ID_FLOATING_ABOUT 2001

// 浮动图标数据结构
typedef struct {
  HWND hwnd;
  HMENU hMenu;
  char process_name[MAX_PATH]; // 要监控的进程名
  char icon_path[MAX_PATH];    // 图标路径
  BOOL process_running;
  HICON hIcon;                // 存储加载的图标
  MenuCommand *menu_commands; // 存储菜单命令的数组
  int menu_command_count;     // 菜单命令的数量
  POINT drag_start;           // 拖动开始位置
  BOOL is_dragging;           // 是否正在拖动
} FloatingIconData;

// 托盘图标窗口过程函数声明
LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// 浮动图标窗口过程函数声明
LRESULT CALLBACK FloatingWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                 LPARAM lParam);

// 检查进程是否运行的函数（UTF-8 进程名，内部用 W API）
BOOL is_process_running(const char *processName) {
  PROCESSENTRY32W pe32;
  HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  BOOL found = FALSE;
  WCHAR *nameW = u8_to_w(processName);

  if (hSnapshot != INVALID_HANDLE_VALUE) {
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (Process32FirstW(hSnapshot, &pe32)) {
      do {
        if (nameW && _wcsicmp(pe32.szExeFile, nameW) == 0) {
          found = TRUE;
          break;
        }
      } while (Process32NextW(hSnapshot, &pe32));
    }
    CloseHandle(hSnapshot);
  }

  free(nameW);
  return found;
}

// 从exe文件提取图标
HICON extract_icon_from_exe(const char *exePath) {
  HICON hIcon = NULL;
  WCHAR *pathW = u8_to_w(exePath);

  // 首先尝试提取大图标
  if (pathW) {
    ExtractIconExW(pathW, 0, &hIcon, NULL, 1);
    free(pathW);
  }

  // 如果没有提取到图标，使用默认图标
  if (hIcon == NULL) {
    hIcon = LoadIcon(NULL, IDI_APPLICATION);
  }

  return hIcon;
}

// 更新托盘图标状态
void update_tray_icon(TrayIconData *trayData) {
  // 检查进程状态
  trayData->process_running = is_process_running(trayData->process_name);

  // 如果进程未运行，删除托盘图标并退出
  if (!trayData->process_running) {
    // 删除托盘图标
    Shell_NotifyIcon(NIM_DELETE, &trayData->nid);
    // L10修复：用DestroyWindow正确销毁窗口（PostMessage直接投递WM_DESTROY
    // 不会真正销毁窗口，导致后续UnregisterClass失败）
    DestroyWindow(trayData->hwnd);
    return;
  }

  // 进程运行时，确保托盘图标存在
  // 修复：检查nid.hWnd是否有效，而不是是否为NULL
  if (trayData->nid.hWnd == NULL || trayData->nid.hWnd != trayData->hwnd) {
    // 重新添加托盘图标
    trayData->nid.hWnd = trayData->hwnd;
    trayData->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    Shell_NotifyIcon(NIM_ADD, &trayData->nid);
  }

  // 更新图标提示文本
  snprintf(trayData->nid.szTip, sizeof(trayData->nid.szTip), "%s - Running",
           trayData->process_name);

  // 根据图标路径设置图标
  if (strlen(trayData->icon_path) > 0 && file_exists_u8(trayData->icon_path)) {
    // 如果指定了图标路径且文件存在，使用指定图标
    HICON hNewIcon = extract_icon_from_exe(trayData->icon_path);
    if (hNewIcon != NULL) {
      // 删除旧图标（如果不是系统图标）
      if (trayData->hIcon != NULL &&
          trayData->hIcon != LoadIcon(NULL, IDI_APPLICATION) &&
          trayData->hIcon != LoadIcon(NULL, IDI_INFORMATION) &&
          trayData->hIcon != LoadIcon(NULL, IDI_ERROR)) {
        DestroyIcon(trayData->hIcon);
      }
      trayData->hIcon = hNewIcon;
      trayData->nid.hIcon = trayData->hIcon;
    }
  } else {
    // 进程运行时使用信息图标
    if (trayData->hIcon != NULL) {
      DestroyIcon(trayData->hIcon);
    }
    trayData->hIcon = LoadIcon(NULL, IDI_INFORMATION);
    trayData->nid.hIcon = trayData->hIcon;
  }

  // 更新托盘图标
  Shell_NotifyIcon(NIM_MODIFY, &trayData->nid);
}

// 创建托盘图标 - XP兼容版本
BOOL create_tray_icon(TrayIconData *trayData, HINSTANCE hInstance,
                      const char *title, const char *processName,
                      const char *iconPath, MenuCommand *menu_commands,
                      int menu_command_count) {
  // 注册窗口类
  WNDCLASS wc = {0};
  wc.lpfnWndProc = TrayWndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = "SPCMDTrayIconClass";
  wc.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(IDI_ICON1));

  if (!RegisterClass(&wc)) {
    return FALSE;
  }

  // 创建隐藏窗口
  trayData->hwnd =
      CreateWindowEx(0, "SPCMDTrayIconClass", "SPCMD Tray Icon Window",
                     WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                     CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL, hInstance, NULL);

   if (!trayData->hwnd) {
    UnregisterClass("SPCMDTrayIconClass", GetModuleHandle(NULL));
    return FALSE;
   }

  // 保存窗口实例数据
  SetWindowLongPtr(trayData->hwnd, GWLP_USERDATA, (LONG_PTR)trayData);

  // 初始化NOTIFYICONDATA结构 - XP兼容版本
  memset(&trayData->nid, 0, sizeof(NOTIFYICONDATA));
  trayData->nid.cbSize = sizeof(NOTIFYICONDATA);
  trayData->nid.hWnd = trayData->hwnd;
  trayData->nid.uID = ID_TRAY_APP_ICON;
  trayData->nid.uCallbackMessage = WM_TRAYICON;

  // 设置提示文本
  strncpy(trayData->nid.szTip, title, sizeof(trayData->nid.szTip) - 1);
  trayData->nid.szTip[sizeof(trayData->nid.szTip) - 1] = '\0';

  // 保存进程名和图标路径
  strncpy(trayData->process_name, processName,
          sizeof(trayData->process_name) - 1);
  trayData->process_name[sizeof(trayData->process_name) - 1] = '\0';

  strncpy(trayData->icon_path, iconPath, sizeof(trayData->icon_path) - 1);
  trayData->icon_path[sizeof(trayData->icon_path) - 1] = '\0';

  // 初始化图标
  trayData->hIcon = NULL;

  // 检查进程是否正在运行
  trayData->process_running = is_process_running(processName);

  // 如果进程未运行，不创建托盘图标
  if (!trayData->process_running) {
    printf("Process '%s' is not running. Tray icon will not be displayed.\n",
           processName);
    // 注销窗口类 - 防止资源泄漏
    UnregisterClass("SPCMDTrayIconClass", GetModuleHandle(NULL));
    return TRUE; // 返回TRUE表示函数执行成功，但不显示图标
  }

  // 设置初始图标
  if (strlen(iconPath) > 0 && file_exists_u8(iconPath)) {
    // 如果指定了图标路径且文件存在，使用指定图标
    trayData->hIcon = extract_icon_from_exe(iconPath);
    trayData->nid.hIcon = trayData->hIcon;
    trayData->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  } else {
    // 否则使用信息图标
    trayData->hIcon = LoadIcon(NULL, IDI_INFORMATION);
    trayData->nid.hIcon = trayData->hIcon;
    trayData->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  }

  // 添加托盘图标 - XP兼容版本
   if (!Shell_NotifyIcon(NIM_ADD, &trayData->nid)) {
    if (trayData->hIcon != NULL &&
        trayData->hIcon != LoadIcon(NULL, IDI_APPLICATION)) {
      DestroyIcon(trayData->hIcon);
    }
    DestroyWindow(trayData->hwnd);
    UnregisterClass("SPCMDTrayIconClass", GetModuleHandle(NULL));
    return FALSE;
   }

  // 保存菜单命令
  trayData->menu_commands = menu_commands;
  trayData->menu_command_count = menu_command_count;

  // 创建右键菜单
  trayData->hMenu = CreatePopupMenu();

  // 添加自定义菜单项
  for (int i = 0; i < menu_command_count; i++) {
    AppendMenu(trayData->hMenu, MF_STRING, ID_TRAY_ABOUT + 1 + i,
               menu_commands[i].name);
  }

  // 添加分隔线
  if (menu_command_count > 0) {
    AppendMenu(trayData->hMenu, MF_SEPARATOR, 0, NULL);
  }

  // 添加About菜单项
  AppendMenu(trayData->hMenu, MF_STRING, ID_TRAY_ABOUT, "About");

  return TRUE;
}

// 销毁托盘图标
void destroy_tray_icon(TrayIconData *trayData) {
  // 删除托盘图标
  Shell_NotifyIcon(NIM_DELETE, &trayData->nid);

  // 销毁图标资源
  if (trayData->hIcon != NULL &&
      trayData->hIcon != LoadIcon(NULL, IDI_APPLICATION) &&
      trayData->hIcon != LoadIcon(NULL, IDI_INFORMATION) &&
      trayData->hIcon != LoadIcon(NULL, IDI_ERROR)) {
    DestroyIcon(trayData->hIcon);
  }

  // 销毁菜单
  if (trayData->hMenu) {
    DestroyMenu(trayData->hMenu);
  }

  // 销毁窗口
  if (trayData->hwnd) {
    DestroyWindow(trayData->hwnd);
  }
}

// 托盘图标窗口过程函数
LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                             LPARAM lParam) {
  TrayIconData *trayData =
      (TrayIconData *)GetWindowLongPtr(hwnd, GWLP_USERDATA);

  switch (msg) {
  case WM_TRAYICON:
    if (wParam == ID_TRAY_APP_ICON) {
      if (lParam == WM_RBUTTONDOWN) {
        // 右键点击显示菜单
        POINT curPoint;
        GetCursorPos(&curPoint);

        // 设置菜单前景窗口以确保菜单正确消失
        SetForegroundWindow(hwnd);

        // 显示上下文菜单
        TrackPopupMenu(trayData->hMenu, TPM_RIGHTBUTTON, curPoint.x, curPoint.y,
                       0, hwnd, NULL);
      } else if (lParam == WM_LBUTTONDOWN) {
        // 左键点击更新状态
        update_tray_icon(trayData);
      }
    }
    break;

  case WM_COMMAND:
    switch (LOWORD(wParam)) {
    case ID_TRAY_EXIT:
      // 移除Exit菜单项处理
      break;

    case ID_TRAY_ABOUT:
      MessageBox(hwnd, "SPCMD System Tray Icon\nMonitoring process status",
                 "About", MB_OK | MB_ICONINFORMATION);
      break;

    default: {
      // 处理自定义菜单项
      int menu_id = LOWORD(wParam);
      int custom_menu_index = menu_id - (ID_TRAY_ABOUT + 1);
      if (custom_menu_index >= 0 &&
          custom_menu_index < trayData->menu_command_count) {
        // 执行对应的命令
        char *command = trayData->menu_commands[custom_menu_index].command;
        if (strlen(command) > 0) {
          // L10修复：检查CreateProcess结果，失败时打印错误
          if (!launch_shell_command_utf8(command, FALSE)) {
            printf("Error: Failed to execute menu command '%s' (error=%lu)\n",
                   command, GetLastError());
          }
        }
      }
      break;
    }
    }
    break;

  case WM_DESTROY:
    PostQuitMessage(0);
    break;

  case WM_TIMER:
    // 定时更新托盘图标状态（每5秒检查一次）
    if (trayData) {
      update_tray_icon(trayData);
    }
    break;

  default:
    return DefWindowProc(hwnd, msg, wParam, lParam);
  }

  return 0;
}

// 浮动图标窗口过程函数
LRESULT CALLBACK FloatingWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                 LPARAM lParam) {
  FloatingIconData *floatingData =
      (FloatingIconData *)GetWindowLongPtr(hwnd, GWLP_USERDATA);

  switch (msg) {
  case WM_CREATE: {
    // 获取传递的参数
    CREATESTRUCT *pcs = (CREATESTRUCT *)lParam;
    floatingData = (FloatingIconData *)pcs->lpCreateParams;
    SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)floatingData);
    floatingData->hwnd = hwnd;
    floatingData->is_dragging = FALSE;

    // 加载图标
    if (strlen(floatingData->icon_path) > 0 &&
        file_exists_u8(floatingData->icon_path)) {
      floatingData->hIcon = extract_icon_from_exe(floatingData->icon_path);
    } else {
      floatingData->hIcon = LoadIcon(NULL, IDI_INFORMATION);
    }

    // 设置窗口图标
    SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)floatingData->hIcon);
    SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)floatingData->hIcon);

    // 创建右键菜单
    floatingData->hMenu = CreatePopupMenu();

    // 添加自定义菜单项
    for (int i = 0; i < floatingData->menu_command_count; i++) {
      AppendMenu(floatingData->hMenu, MF_STRING, ID_FLOATING_ABOUT + 1 + i,
                 floatingData->menu_commands[i].name);
    }

    // 添加分隔线
    if (floatingData->menu_command_count > 0) {
      AppendMenu(floatingData->hMenu, MF_SEPARATOR, 0, NULL);
    }

    // 添加About菜单项
    AppendMenu(floatingData->hMenu, MF_STRING, ID_FLOATING_ABOUT, "About");

    // 设置定时器，每1秒更新一次状态
    SetTimer(hwnd, 1, 1000, NULL);

    break;
  }

  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);

    // 获取客户区大小
    RECT rect;
    GetClientRect(hwnd, &rect);

    // 绘制图标
    if (floatingData->hIcon) {
      DrawIcon(hdc, 0, 0, floatingData->hIcon);
    }

    EndPaint(hwnd, &ps);
    break;
  }

  case WM_LBUTTONDOWN: {
    // 开始拖动
    floatingData->is_dragging = TRUE;

    // 保存鼠标相对于窗口的初始位置
    floatingData->drag_start.x = LOWORD(lParam);
    floatingData->drag_start.y = HIWORD(lParam);

    SetCapture(hwnd);
    break;
  }

  case WM_MOUSEMOVE: {
    if (floatingData->is_dragging) {
      // 获取鼠标当前的屏幕坐标
      POINT cursor_pos;
      GetCursorPos(&cursor_pos);

      // 获取窗口当前位置和大小
      RECT window_rect;
      GetWindowRect(hwnd, &window_rect);

      // 计算新的窗口位置（鼠标位置减去初始偏移量）
      int new_x = cursor_pos.x - floatingData->drag_start.x;
      int new_y = cursor_pos.y - floatingData->drag_start.y;

      // 移动窗口
      MoveWindow(hwnd, new_x, new_y, window_rect.right - window_rect.left,
                 window_rect.bottom - window_rect.top, TRUE);
    }
    break;
  }

  case WM_LBUTTONUP: {
    // 结束拖动
    floatingData->is_dragging = FALSE;
    ReleaseCapture();
    break;
  }

  case WM_RBUTTONDOWN: {
    // 右键点击显示菜单
    POINT curPoint;
    GetCursorPos(&curPoint);

    // 设置菜单前景窗口以确保菜单正确消失
    SetForegroundWindow(hwnd);

    // 显示上下文菜单
    TrackPopupMenu(floatingData->hMenu, TPM_RIGHTBUTTON, curPoint.x, curPoint.y,
                   0, hwnd, NULL);
    break;
  }

  case WM_COMMAND: {
    switch (LOWORD(wParam)) {
    case ID_FLOATING_ABOUT:
      MessageBox(hwnd, "SPCMD Floating Icon\nMonitoring process status",
                 "About", MB_OK | MB_ICONINFORMATION);
      break;

    default: {
      // 处理自定义菜单项
      int menu_id = LOWORD(wParam);
      int custom_menu_index = menu_id - (ID_FLOATING_ABOUT + 1);
      if (custom_menu_index >= 0 &&
          custom_menu_index < floatingData->menu_command_count) {
        // 执行对应的命令
        char *command = floatingData->menu_commands[custom_menu_index].command;
        if (strlen(command) > 0) {
          // L10修复：检查CreateProcess结果，失败时打印错误
          if (!launch_shell_command_utf8(command, FALSE)) {
            printf("Error: Failed to execute menu command '%s' (error=%lu)\n",
                   command, GetLastError());
          }
        }
      }
      break;
    }
    }
    break;
  }

   case WM_TIMER: {
    if (!floatingData) {
      break;
    }
    floatingData->process_running =
        is_process_running(floatingData->process_name);
    if (!floatingData->process_running) {
      // L10修复：正确销毁窗口
      DestroyWindow(hwnd);
    }
    break;
   }

   case WM_DESTROY: {
    if (!floatingData) {
      PostQuitMessage(0);
      break;
    }
    // 清理资源
    KillTimer(hwnd, 1);

    // 销毁菜单
    if (floatingData->hMenu) {
      DestroyMenu(floatingData->hMenu);
      floatingData->hMenu = NULL;
    }

    // 销毁图标
    if (floatingData->hIcon != NULL &&
        floatingData->hIcon != LoadIcon(NULL, IDI_APPLICATION) &&
        floatingData->hIcon != LoadIcon(NULL, IDI_INFORMATION) &&
        floatingData->hIcon != LoadIcon(NULL, IDI_ERROR)) {
      DestroyIcon(floatingData->hIcon);
      floatingData->hIcon = NULL;
    }

    PostQuitMessage(0);
    break;
  }

  default:
    return DefWindowProc(hwnd, msg, wParam, lParam);
  }

  return 0;
}

// 托盘图标命令
void cmd_tray(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd tray [--process=process_name] [--title=title] [--icon=icon_path] [--path=process_path] [--menu=\"name,command\"]\n");
      printf("--menu can be repeated; if --path is provided, process name/icon are auto-detected\n");
      return;
    }
  }

  // Parse parameters
  char process_name[MAX_PATH] = "python.exe"; // default process name
  char title[MAX_PATH] = "SPCMD Tray";        // default title
  char icon_path[MAX_PATH] = "";    // default icon path (use system default)
  char process_path[MAX_PATH] = ""; // process path for auto detection

  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--process=", 10) == 0) {
      strncpy(process_name, argv[i] + 10, MAX_PATH - 1);
      process_name[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--title=", 8) == 0) {
      strncpy(title, argv[i] + 8, MAX_PATH - 1);
      title[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--path=", 7) == 0) {
      strncpy(process_path, argv[i] + 7, MAX_PATH - 1);
      process_path[MAX_PATH - 1] = '\0';

      // Auto detect process name from path
      char *fileName = strrchr(process_path, '\\');
      if (fileName == NULL) {
        fileName = process_path;
      } else {
        fileName++; // Skip the backslash
      }

      // Copy the file name (with extension) as process name
      strncpy(process_name, fileName, MAX_PATH - 1);
      process_name[MAX_PATH - 1] = '\0';

      // Also use the process path as icon path
      strncpy(icon_path, process_path, MAX_PATH - 1);
      icon_path[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--icon=", 7) == 0) {
      // 保留对--icon参数的支持以保持向后兼容性
      strncpy(icon_path, argv[i] + 7, MAX_PATH - 1);
      icon_path[MAX_PATH - 1] = '\0';
    } else if (strncmp(argv[i], "--menu=", 7) == 0) {
      // 由 parse_menu_args 统一解析
    } else if (argv[i][0] != '-') {
      // 如果参数不是以-开头，则认为是图标路径
      strncpy(icon_path, argv[i], MAX_PATH - 1);
      icon_path[MAX_PATH - 1] = '\0';
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  printf("Starting system tray icon for process monitoring...\n");
  printf("Process to monitor: %s\n", process_name);
  printf("Title: %s\n", title);
  if (strlen(icon_path) > 0) {
    printf("Icon path: %s\n", icon_path);
  }

  // 处理menu参数
  // M1修复：直接解析argv，支持多次--menu
  MenuCommand *menu_commands = NULL;
  int menu_command_count = 0;
  parse_menu_args(argc, argv, &menu_commands, &menu_command_count);

  // 检查进程是否正在运行
  if (!is_process_running(process_name)) {
    printf("Process '%s' is not running. Tray icon will not be displayed.\n",
           process_name);
    printf("Tray icon terminated.\n");
    if (menu_commands) {
      free(menu_commands);
    }
    return;
  }

  printf("Process is running. Creating tray icon...\n");

  // 初始化COM库
  CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

  // 创建托盘图标数据结构
  TrayIconData trayData = {0};

  // 创建托盘图标
  if (!create_tray_icon(&trayData, GetModuleHandle(NULL), title, process_name,
                        icon_path, menu_commands, menu_command_count)) {
    printf("Error: Failed to create system tray icon\n");
    CoUninitialize();
    // 失败路径同样释放菜单命令内存
    if (menu_commands) {
      free(menu_commands);
    }
    g_cmd_rc = 1;
    return;
  }

  // 设置定时器，每5秒更新一次状态
  SetTimer(trayData.hwnd, 1, 5000, NULL);

  // 初始更新图标状态
  update_tray_icon(&trayData);

  // 常驻消息循环：脱离此前附加的父控制台，避免关闭控制台/Ctrl+C 波及本进程
  FreeConsole();

  // 消息循环
  MSG msg;
  int msg_ret;
  while ((msg_ret = GetMessage(&msg, NULL, 0, 0)) != 0) {
    if (msg_ret == -1) {
      break;
    }
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  // 清理资源
  KillTimer(trayData.hwnd, 1);
  destroy_tray_icon(&trayData);
  CoUninitialize();

  // 释放菜单命令内存
  if (menu_commands) {
    free(menu_commands);
  }

  printf("System tray icon terminated\n");
}

// 核心功能函数 - 浮动图标

// 创建浮动图标
BOOL create_floating_icon(FloatingIconData *floatingData, HINSTANCE hInstance,
                          const char *title, const char *processName,
                          const char *iconPath, MenuCommand *menu_commands,
                          int menu_command_count) {
  // 注册窗口类
  WNDCLASS wc = {0};
  wc.lpfnWndProc = FloatingWndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = "SPCMDFloatingIconClass";
  wc.hIcon = LoadIconA(hInstance, MAKEINTRESOURCEA(IDI_ICON1));
  wc.hCursor = LoadCursor(NULL, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

  if (!RegisterClass(&wc)) {
    return FALSE;
  }

  // 保存进程名和图标路径
  strncpy(floatingData->process_name, processName,
          sizeof(floatingData->process_name) - 1);
  floatingData->process_name[sizeof(floatingData->process_name) - 1] = '\0';

  strncpy(floatingData->icon_path, iconPath,
          sizeof(floatingData->icon_path) - 1);
  floatingData->icon_path[sizeof(floatingData->icon_path) - 1] = '\0';

  // 保存菜单命令
  floatingData->menu_commands = menu_commands;
  floatingData->menu_command_count = menu_command_count;

  // 检查进程是否正在运行
  floatingData->process_running = is_process_running(processName);
  if (!floatingData->process_running) {
    // 注销窗口类 - 防止资源泄漏
    UnregisterClass("SPCMDFloatingIconClass", GetModuleHandle(NULL));
    return FALSE;
  }

  // 计算窗口大小（基于图标大小）
  int icon_size = GetSystemMetrics(SM_CXICON); // 使用大图标大小（通常32x32）
  int window_width = icon_size;                // 图标大小 + 边距
  int window_height = icon_size;

  // 计算窗口位置（屏幕居中）
  int screen_width = GetSystemMetrics(SM_CXSCREEN);
  int screen_height = GetSystemMetrics(SM_CYSCREEN);
  int x = (screen_width - window_width) / 2;   // 水平居中
  int y = (screen_height - window_height) / 2; // 垂直居中

  // 创建浮动窗口
  HWND hwnd = CreateWindowEx(
      WS_EX_TOPMOST | WS_EX_LAYERED |
          WS_EX_TOOLWINDOW, // 顶层、分层、工具窗口（不在任务栏显示）
      "SPCMDFloatingIconClass", title,
      WS_POPUP | WS_VISIBLE, // 弹出窗口，可见
      x, y, window_width, window_height, NULL, NULL, hInstance, floatingData);

  if (!hwnd) {
    UnregisterClass("SPCMDFloatingIconClass", hInstance);
    return FALSE;
  }

  // 设置窗口透明度
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);

  return TRUE;
}

// 更新浮动图标状态
void update_floating_icon(FloatingIconData *floatingData) {
  // 检查进程状态
  floatingData->process_running =
      is_process_running(floatingData->process_name);
  if (!floatingData->process_running) {
    // 进程未运行，销毁窗口（L10修复：用DestroyWindow替代直接投递WM_DESTROY）
    DestroyWindow(floatingData->hwnd);
  }
}

// 销毁浮动图标
void destroy_floating_icon(FloatingIconData *floatingData) {
  // 销毁菜单
  if (floatingData->hMenu) {
    DestroyMenu(floatingData->hMenu);
    floatingData->hMenu = NULL;
  }

  // 销毁图标
  if (floatingData->hIcon != NULL &&
      floatingData->hIcon != LoadIcon(NULL, IDI_APPLICATION) &&
      floatingData->hIcon != LoadIcon(NULL, IDI_INFORMATION) &&
      floatingData->hIcon != LoadIcon(NULL, IDI_ERROR)) {
    DestroyIcon(floatingData->hIcon);
    floatingData->hIcon = NULL;
  }

  // 销毁窗口
  if (floatingData->hwnd) {
    DestroyWindow(floatingData->hwnd);
    floatingData->hwnd = NULL;
  }

  // 注销窗口类
  UnregisterClass("SPCMDFloatingIconClass", GetModuleHandle(NULL));
}

// 浮动图标命令
void cmd_floating(int argc, char *argv[]) {

  // L12修复：支持--h/--help
  for (int i = 2; i < argc; i++) {
    if (strcmp(argv[i], "--h") == 0 || strcmp(argv[i], "--help") == 0) {
      printf("Usage: spcmd floating [--process=process_name] [--title=title] [--icon=icon_path] [--path=process_path] [--menu=\"name,command\"]\n");
      printf("--menu can be repeated; if --path is provided, process name/icon are auto-detected\n");
      return;
    }
  }

  // 使用新的参数解析框架
  ParamDefinition param_defs[] = {
      {"process", NULL, FALSE, FALSE}, // 要监控的进程名
      {"title", NULL, FALSE, FALSE},   // 浮动图标的标题
      {"path", NULL, FALSE, FALSE},    // 进程路径，用于自动检测进程名和图标路径
      {"icon", NULL, FALSE, FALSE},    // 图标路径
      {"menu", NULL, FALSE, TRUE}      // 菜单命令，支持多个，格式：name,command
  };

  ParamContext *context = create_param_context(param_defs, 5);
  if (!context) {
    printf("Error: Failed to create parameter context\n");
    g_cmd_rc = 1;
    return;
  }

  // 解析参数
  parse_parameters(context, argc, argv, 2);
  if (context->parse_error) {
    free_param_context(context);
    g_cmd_rc = 1;
    return;
  }

  // 获取参数值，使用默认值
  char process_name[MAX_PATH] = "python.exe"; // default process name
  char title[MAX_PATH] = "SPCMD Floating";    // default title
  char icon_path[MAX_PATH] = "";    // default icon path (use system default)
  char process_path[MAX_PATH] = ""; // process path for auto detection

  // 处理参数值
  const char *process_value = get_param_value(context, "process");
  if (process_value) {
    strncpy(process_name, process_value, MAX_PATH - 1);
    process_name[MAX_PATH - 1] = '\0';
  }

  const char *title_value = get_param_value(context, "title");
  if (title_value) {
    strncpy(title, title_value, MAX_PATH - 1);
    title[MAX_PATH - 1] = '\0';
  }

  const char *path_value = get_param_value(context, "path");
  if (path_value) {
    strncpy(process_path, path_value, MAX_PATH - 1);
    process_path[MAX_PATH - 1] = '\0';

    // Auto detect process name from path
    char *fileName = strrchr(process_path, '\\');
    if (fileName == NULL) {
      fileName = process_path;
    } else {
      fileName++; // Skip the backslash
    }

    // Copy the file name (with extension) as process name
    strncpy(process_name, fileName, MAX_PATH - 1);
    process_name[MAX_PATH - 1] = '\0';

    // Also use the process path as icon path
    strncpy(icon_path, process_path, MAX_PATH - 1);
    icon_path[MAX_PATH - 1] = '\0';
  }

  const char *icon_value = get_param_value(context, "icon");
  if (icon_value) {
    strncpy(icon_path, icon_value, MAX_PATH - 1);
    icon_path[MAX_PATH - 1] = '\0';
  }

  // 处理menu参数
  // M1修复：直接解析argv，支持多次--menu
  MenuCommand *menu_commands = NULL;
  int menu_command_count = 0;
  parse_menu_args(argc, argv, &menu_commands, &menu_command_count);

  // 释放参数上下文
  free_param_context(context);

  printf("Starting floating icon for process monitoring...\n");
  printf("Process to monitor: %s\n", process_name);
  printf("Title: %s\n", title);
  if (strlen(icon_path) > 0) {
    printf("Icon path: %s\n", icon_path);
  }

  // 打印菜单命令
  if (menu_command_count > 0) {
    printf("Menu commands: %d\n", menu_command_count);
    for (int i = 0; i < menu_command_count; i++) {
      printf("  %s: %s\n", menu_commands[i].name, menu_commands[i].command);
    }
  }

  // 检查进程是否正在运行
  if (!is_process_running(process_name)) {
    printf(
        "Process '%s' is not running. Floating icon will not be displayed.\n",
        process_name);
    printf("Floating icon terminated.\n");
    if (menu_commands) {
      free(menu_commands);
    }
    return;
  }

  printf("Process is running. Creating floating icon...\n");

  // 初始化COM库
  CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

  // 创建浮动图标数据结构
  FloatingIconData floatingData = {0};

  // 创建浮动图标
  if (!create_floating_icon(&floatingData, GetModuleHandle(NULL), title,
                            process_name, icon_path, menu_commands,
                            menu_command_count)) {
    printf("Error: Failed to create floating icon\n");
    CoUninitialize();
    if (menu_commands) {
      free(menu_commands);
    }
    g_cmd_rc = 1;
    return;
  }

  // 常驻消息循环：脱离此前附加的父控制台，避免关闭控制台/Ctrl+C 波及本进程
  FreeConsole();

  // 消息循环
  MSG msg;
  int msg_ret;
  while ((msg_ret = GetMessage(&msg, NULL, 0, 0)) != 0) {
    if (msg_ret == -1) {
      break;
    }
    TranslateMessage(&msg);
    DispatchMessage(&msg);
  }

  // 清理资源
  destroy_floating_icon(&floatingData);
  CoUninitialize();

  // 释放菜单命令内存
  if (menu_commands) {
    free(menu_commands);
  }

  printf("Floating icon terminated\n");
}

// 参数解析函数实现

// 创建参数上下文
ParamContext *create_param_context(ParamDefinition *param_defs, int count) {
  ParamContext *context = (ParamContext *)malloc(sizeof(ParamContext));
  if (!context)
    return NULL;

  context->params = (ParamDefinition *)malloc(sizeof(ParamDefinition) * count);
  if (!context->params) {
    free(context);
    return NULL;
  }

  context->param_count = count;
  context->parse_error = FALSE;

  // 复制参数定义
  for (int i = 0; i < count; i++) {
    context->params[i] = param_defs[i];
    context->params[i].value = NULL;
    context->params[i].has_been_set = FALSE;
  }

  return context;
}

// 解析命令行参数
BOOL parse_parameters(ParamContext *context, int argc, char *argv[],
                      int start_arg) {
  if (!context)
    return FALSE;

  for (int i = start_arg; i < argc; i++) {
    // 检查是否以 -- 开头的参数
    if (strncmp(argv[i], "--", 2) == 0) {
      char *param_name = argv[i] + 2;
      char *equals_pos = strchr(param_name, '=');

      if (equals_pos) {
        // 分离参数名和值
        *equals_pos = '\0'; // 将=替换为字符串结束符
        char *param_value = equals_pos + 1;

        // 查找对应的参数定义
        BOOL matched = FALSE;
        for (int j = 0; j < context->param_count; j++) {
          if (strcmp(context->params[j].name, param_name) == 0) {
            // 分配内存并复制参数值（重复参数释放旧值）
            free(context->params[j].value);
            context->params[j].value = _strdup(param_value);
            context->params[j].has_been_set = TRUE;
            matched = TRUE;
            break;
          }
        }

        // 恢复=符号（可选，但为了不破坏原始参数）
        *equals_pos = '=';

        if (!matched) {
          printf("Error: unknown argument: %s\n", argv[i]);
          context->parse_error = TRUE;
        }
      } else {
        printf("Error: unknown argument: %s\n", argv[i]);
        context->parse_error = TRUE;
      }
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      context->parse_error = TRUE;
    }
  }

  return TRUE;
}

// 获取字符串参数
const char *get_param_value(ParamContext *context, const char *param_name) {
  if (!context || !param_name)
    return NULL;

  for (int i = 0; i < context->param_count; i++) {
    if (strcmp(context->params[i].name, param_name) == 0) {
      return context->params[i].value;
    }
  }

  return NULL;
}

// 获取整数参数
int get_param_int_value(ParamContext *context, const char *param_name,
                        int default_value) {
  const char *str_value = get_param_value(context, param_name);
  if (!str_value)
    return default_value;

  // High #5修复：使用safe_strtoi替代atoi
  return safe_strtoi(str_value, INT_MIN, INT_MAX, default_value);
}

// 检查参数是否已设置
BOOL is_param_set(ParamContext *context, const char *param_name) {
  if (!context || !param_name)
    return FALSE;

  for (int i = 0; i < context->param_count; i++) {
    if (strcmp(context->params[i].name, param_name) == 0) {
      return context->params[i].has_been_set;
    }
  }

  return FALSE;
}

// 检查必填参数是否已设置
BOOL check_required_params(ParamContext *context) {
  if (!context)
    return FALSE;

  BOOL all_required_set = TRUE;

  for (int i = 0; i < context->param_count; i++) {
    if (context->params[i].is_required && !context->params[i].has_been_set) {
      printf("Error: Required parameter '--%s' is missing\n",
             context->params[i].name);
      all_required_set = FALSE;
    }
  }

  return all_required_set;
}

// 释放参数上下文
void free_param_context(ParamContext *context) {
  if (!context)
    return;

  if (context->params) {
    for (int i = 0; i < context->param_count; i++) {
      if (context->params[i].value) {
        free(context->params[i].value);
      }
    }
    free(context->params);
}

  free(context);
}

// TCP Socket通信命令
void cmd_ipc(int argc, char *argv[]) {
  char host[64] = "127.0.0.1";
  int port = 0;
  const char *value = "";

  // 解析参数
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--host=", 7) == 0) {
       strncpy(host, argv[i] + 7, sizeof(host) - 1);
      host[sizeof(host) - 1] = '\0';
    } else if (strncmp(argv[i], "--port=", 7) == 0) {
      port = safe_strtoi(argv[i] + 7, 1, 65535, 0);
    } else if (strncmp(argv[i], "--value=", 8) == 0) {
      value = argv[i] + 8;
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "--h") == 0) {
      printf("TCP Socket communication command usage:\n\n");
      printf("  spcmd ipc --host=IP --port=PORT --value=DATA  - Send data via TCP\n\n");
      printf("Parameters:\n");
      printf("  --host=IP       - Target IP address (default: 127.0.0.1)\n");
      printf("  --port=PORT     - Target port (required)\n");
      printf("  --value=DATA    - Data to send (required)\n\n");
      printf("Examples:\n");
      printf("  spcmd ipc --host=127.0.0.1 --port=9999 --value=hello\n");
      printf("  spcmd ipc --host=192.168.1.100 --port=8080 --value=test\n");
      return;
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  // 检查必需参数
  if (port <= 0) {
    printf("Error: --port is required\n");
    g_cmd_rc = 1;
    return;
  }
  if (value == NULL || strlen(value) == 0) {
    printf("Error: --value is required\n");
    g_cmd_rc = 1;
    return;
  }

  // 初始化Winsock
  WSADATA wsaData;
  if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
    printf("Error: Failed to initialize Winsock\n");
    g_cmd_rc = 1;
    return;
  }

  // 创建socket
  SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
  if (sock == INVALID_SOCKET) {
    printf("Error: Failed to create socket\n");
    WSACleanup();
    g_cmd_rc = 1;
    return;
  }

  // 连接服务器
  struct sockaddr_in server;
  server.sin_family = AF_INET;
  server.sin_addr.s_addr = inet_addr(host);
  server.sin_port = htons(port);

  if (server.sin_addr.s_addr == INADDR_NONE) {
    printf("Error: Invalid IP address: %s\n", host);
    closesocket(sock);
    WSACleanup();
    g_cmd_rc = 1;
    return;
  }

  if (connect(sock, (struct sockaddr*)&server, sizeof(server)) == SOCKET_ERROR) {
    printf("Error: Cannot connect to %s:%d, error: %d\n", host, port, WSAGetLastError());
    closesocket(sock);
    WSACleanup();
    g_cmd_rc = 1;
    return;
  }

  // 发送数据
  if (send(sock, value, strlen(value), 0) == SOCKET_ERROR) {
    printf("Error: Failed to send data, error: %d\n", WSAGetLastError());
    g_cmd_rc = 1;
  } else {
    printf("Message sent to %s:%d: %s\n", host, port, value);
  }

   closesocket(sock);
   WSACleanup();
}

// NTP时间同步命令
void cmd_timesync(int argc, char *argv[]) {
  // 默认NTP服务器
  char serverIP[64] = "time.windows.com";

  // 解析参数
  for (int i = 2; i < argc; i++) {
    if (strncmp(argv[i], "--server=", 9) == 0) {
      strncpy(serverIP, argv[i] + 9, sizeof(serverIP) - 1);
      serverIP[sizeof(serverIP) - 1] = '\0';
    } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "--h") == 0) {
      printf("Time synchronization command usage:\n");
      printf("  spcmd timesync                 - Sync time using default server\n");
      printf("  spcmd timesync --server=ip     - Sync time using specified NTP server\n\n");
      printf("Examples:\n");
      printf("  spcmd timesync\n");
      printf("  spcmd timesync --server=time.windows.com\n");
      printf("  spcmd timesync --server=192.168.1.1\n");
      return;
    } else {
      printf("Error: unknown argument: %s\n", argv[i]);
      g_cmd_rc = 1;
      return;
    }
  }

  printf("Synchronizing time from: %s\n", serverIP);

  // 创建UDP socket
  SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (sock == INVALID_SOCKET) {
    printf("Error: Failed to create socket\n");
    g_cmd_rc = 1;
    return;
  }

  // 设置socket超时
  DWORD timeout = 5000; // 5秒超时
  setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout, sizeof(timeout));

  // 解析服务器地址
  struct hostent *host = gethostbyname(serverIP);
  if (!host) {
    printf("Error: Cannot resolve server address: %s\n", serverIP);
    closesocket(sock);
    g_cmd_rc = 1;
    return;
  }

  struct sockaddr_in serverAddr;
  memset(&serverAddr, 0, sizeof(serverAddr));
  serverAddr.sin_family = AF_INET;
  serverAddr.sin_port = htons(123); // NTP端口
  memcpy(&serverAddr.sin_addr.s_addr, host->h_addr_list[0], host->h_length);

  // 构建NTP请求包（48字节）
  char ntpRequest[48];
  memset(ntpRequest, 0, sizeof(ntpRequest));
  ntpRequest[0] = 0x1B; // LI=0, VN=3, Mode=3 (client)

  // 发送NTP请求
  int sendResult = sendto(sock, ntpRequest, sizeof(ntpRequest), 0,
                          (struct sockaddr *)&serverAddr, sizeof(serverAddr));
  if (sendResult == SOCKET_ERROR) {
    printf("Error: Failed to send NTP request\n");
    closesocket(sock);
    g_cmd_rc = 1;
    return;
  }

  // 接收NTP响应
  char ntpResponse[48];
  struct sockaddr_in fromAddr;
  int fromLen = sizeof(fromAddr);
  int recvResult = recvfrom(sock, ntpResponse, sizeof(ntpResponse), 0,
                            (struct sockaddr *)&fromAddr, &fromLen);
  closesocket(sock);

  if (recvResult == SOCKET_ERROR) {
    printf("Error: No response from NTP server (timeout or error)\n");
    g_cmd_rc = 1;
    return;
  }

  if (recvResult < 48) {
    printf("Error: Invalid NTP response\n");
    g_cmd_rc = 1;
    return;
  }

  // 解析NTP时间戳（第40-43字节是秒数部分，MSB first）
  // NTP时间从1900年1月1日开始，需要转换到1970年1月1日（Unix epoch）
  // 2208988800 = (70 * 365 + 17) * 24 * 60 * 60 (1900到1970的秒数差)
  unsigned int ntpSeconds = (unsigned char)ntpResponse[40];
  ntpSeconds = (ntpSeconds << 8) | (unsigned char)ntpResponse[41];
  ntpSeconds = (ntpSeconds << 8) | (unsigned char)ntpResponse[42];
  ntpSeconds = (ntpSeconds << 8) | (unsigned char)ntpResponse[43];

  // 转换为Unix时间戳
  time_t unixTime = ntpSeconds - 2208988800UL;

  // 显示当前时间和同步后的时间
  printf("Current system time: ");
  SYSTEMTIME st;
  GetLocalTime(&st);
  printf("%04d-%02d-%02d %02d:%02d:%02d\n", st.wYear, st.wMonth, st.wDay,
         st.wHour, st.wMinute, st.wSecond);

  struct tm *timeinfo = localtime(&unixTime);
  if (timeinfo) {
    printf("Target time (from %s): ", serverIP);
    printf("%04d-%02d-%02d %02d:%02d:%02d\n", timeinfo->tm_year + 1900,
           timeinfo->tm_mon + 1, timeinfo->tm_mday, timeinfo->tm_hour,
           timeinfo->tm_min, timeinfo->tm_sec);

    // 设置系统时间
    SYSTEMTIME newTime;
    newTime.wYear = timeinfo->tm_year + 1900;
    newTime.wMonth = timeinfo->tm_mon + 1;
    newTime.wDayOfWeek = timeinfo->tm_wday;
    newTime.wDay = timeinfo->tm_mday;
    newTime.wHour = timeinfo->tm_hour;
    newTime.wMinute = timeinfo->tm_min;
    newTime.wSecond = timeinfo->tm_sec;
    newTime.wMilliseconds = 0;

    // 需要管理员权限来设置系统时间
    if (!IsRunAsAdmin()) {
      printf("\nNote: Setting system time requires administrator privileges.\n");
      printf("Please run as administrator to apply the time change.\n");
    } else {
      if (SetLocalTime(&newTime)) {
        printf("\nTime synchronized successfully!\n");
      } else {
        printf("\nError: Failed to set system time (error=%lu)\n", GetLastError());
        g_cmd_rc = 1;
      }
    }
  } else {
    printf("Error: Failed to parse NTP response\n");
    g_cmd_rc = 1;
  }
}

//==============================================================================
//==============================================================================
// 命令实现 - 获取环境变量
//==============================================================================
void cmd_getenv(int argc, char *argv[]) {
  if (argc < 3 || strcmp(argv[2], "--help") == 0 || strcmp(argv[2], "--h") == 0) {
    printf("Get environment variable command usage:\n\n");
    printf("  spcmd getenv VARIABLE_NAME  - Get the value of an environment variable\n\n");
    printf("Examples:\n");
    printf("  spcmd getenv PATH\n");
    printf("  spcmd getenv WINDIR\n");
    printf("  spcmd getenv USERNAME\n");
    return;
  }

  if (argc > 3) {
    printf("Error: unknown argument: %s\n", argv[3]);
    g_cmd_rc = 1;
    return;
  }

  const char *var_name = argv[2];
  // 使用宽字符 API 读取环境变量，再转 UTF-8 输出，避免中文/Unicode 值乱码
  WCHAR *wname = u8_to_w(var_name);
  if (!wname) {
    printf("Error: Failed to convert variable name\n");
    g_cmd_rc = 1;
    return;
  }
  SetLastError(ERROR_SUCCESS);
  DWORD needed = GetEnvironmentVariableW(wname, NULL, 0);
  DWORD err = GetLastError();
  if (needed == 0) {
    free(wname);
    if (err == ERROR_ENVVAR_NOT_FOUND) {
      printf("Error: Environment variable '%s' not found\n", var_name);
      g_cmd_rc = 1;
    } else {
      // 变量存在但值为空
      printf("\n");
    }
    return;
  }
  WCHAR *wvalue = (WCHAR *)malloc(needed * sizeof(WCHAR));
  if (!wvalue) {
    free(wname);
    printf("Error: Memory allocation failed\n");
    g_cmd_rc = 1;
    return;
  }
  DWORD got = GetEnvironmentVariableW(wname, wvalue, needed);
  free(wname);
  if (got == 0 && GetLastError() != ERROR_SUCCESS) {
    free(wvalue);
    printf("Error: Environment variable '%s' not found\n", var_name);
    g_cmd_rc = 1;
    return;
  }
  char *var_value = w_to_u8(wvalue);
  free(wvalue);
  if (!var_value) {
    printf("Error: Failed to convert environment variable value\n");
    g_cmd_rc = 1;
    return;
  }
  printf("%s\n", var_value);
  free(var_value);
}

//==============================================================================
// 命令实现 - 根据可执行文件名获取窗口句柄
//==============================================================================
int cmd_get_hwnd_by_exe(int argc, char *argv[]) {
  if (argc < 3 || strcmp(argv[2], "--help") == 0 ||
      strcmp(argv[2], "--h") == 0) {
    printf("Get window handle by executable name usage:\n\n");
    printf("  spcmd get_hwnd_by_exe <exe_name>\n\n");
    printf("Examples:\n");
    printf("  spcmd get_hwnd_by_exe notepad.exe\n");
    return 0;
  }

  if (argc > 3) {
    printf("Error: unknown argument: %s\n", argv[3]);
    return 1;
  }

  const char *exeName = argv[2];

  ProcessIdList *pidList = get_pids_by_exe_name(exeName);
  if (!pidList) {
    printf("Error: Failed to get process list\n");
    return 1;
  }

  if (pidList->count == 0) {
    printf("No process found with name '%s'\n", exeName);
    free_pid_list(pidList);
    return 1;
  }

  GetHWNDData data;
  data.pidList = pidList;
  data.matchCount = 0;

  EnumWindows(EnumWindowsProcGetHWND, (LPARAM)&data);

  free_pid_list(pidList);

  if (data.matchCount == 0) {
    printf("No visible windows found for process '%s'\n", exeName);
    return 1;
  }

  return 0;
}
