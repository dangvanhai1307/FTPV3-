# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Yêu cầu đồ án LTHTM
- Đề tài: FTP Client v3 + FTP Server v3.
- C++, giao diện dòng lệnh, dùng thư viện của giảng viên, không được thay.
  - Thư viện của thầy (không sửa, phải giống hệt main): `socket.*`, `tcpsocket.*`, `tcpclient.*`, `cli.*`. Chỉ sửa tệp của mình (`ftpclient.*`, `ftpcli.*`, `main.cpp`); cần thêm hành vi thì kế thừa lớp của thư viện.
- Client: đăng nhập, xem đường dẫn hiện tại, chuyển thư mục, upload và download 1 file (Passive Mode), đổi tên 1 file.
- Server: USER, PASS, CWD, PASV, RETR, STOR, RNFR, RNTO, QUIT; start/stop/restart, đọc file cấu hình, nhiều client đồng thời.

## Quy tắc làm việc
- Giải thích kế hoạch trước, được đồng ý mới sửa code.
- Trả lời bằng tiếng Việt.

## Project

A console FTP client in C++ (university network-programming coursework, "LTHTM"). Features are tracked by course requirement IDs that appear in code comments: C1 open/login, C2 `pwd`, C3 `cd` (alias `cwd`), C4 `put`, C5 `get`, C6 `rename`, C7 `close`/`quit` (both send QUIT and expect 221; `quit` also exits). CLI command names were decided by the owner: keep `open` and `login` as separate commands, use `put` (not `upload`). User-facing messages and comments are in Vietnamese without diacritics (e.g. "Chua dang nhap."); keep that style when adding output.

**Scope: FTP Client only.** The owner of this repo works only on the FTP Client. Never write or modify FTP Server code. Any Server-side material in the course docs/spec is protocol reference only (expected commands, reply codes, behavior); use it to make the Client correct, not as something to implement.

## Build and run

The primary target is Windows via Visual Studio (`FtpClient.sln` / `FtpClient.vcxproj`, toolset v143, links `ws2_32.lib`, output in `bin\<Platform>\<Config>\`). From a Developer prompt:

```
msbuild FtpClient.sln /p:Configuration=Debug /p:Platform=x64
```

The sources are also portable (`#ifdef _WIN32` in the socket layer) and build on Linux with g++, which is the quickest way to compile-check in this environment:

```
g++ -std=c++11 -Wall -include cstring *.cpp -o /tmp/ftpclient
```

`-include cstring` mirrors the project's `ForcedIncludeFiles` setting; some files rely on it instead of including `<cstring>` themselves. When adding a `.cpp`/`.h`, also add it to the `ClCompile`/`ClInclude` lists in `FtpClient.vcxproj`.

There is no test suite or linter. Testing is manual against a real FTP server: run the binary, then e.g. `open <host> [port]`, `login` (prompts for user/password), `pwd`, `cd`, `put a.txt /`, `get /a.txt`, `rename`, `close`, `quit`. `a.txt`, `b.txt`, `c.txt` are sample files for upload tests.

## Architecture

Layered, each layer inheriting from or wrapping the one below:

- `socket.*` / `tcpsocket.*`: thin cross-platform BSD/WinSock wrapper (based on Donahoo's "C++ sockets", updated by Phong Bui). Errors are thrown as `SocketException`. `TcpSocket::recvLine` reads byte by byte until `\r\n`. `close()` sets the descriptor to -1 and `connect()` recreates the socket, so a closed socket can be reopened.
- `tcpclient.*`: `TcpClient` wraps a `TcpSocket` and converts exceptions into return values/`cerr` output plus a `connected` flag. Code above this layer does not use exceptions.
- `ftpclient.*`: `FtpClient` **is a** `TcpClient` (the control connection) and **has a** `FtpDataClient dataClient` (a `TcpClient` subclass defined in `ftpclient.h` that adds `sendChecked()`, returning false on send errors, so `put` stops when the data channel drops) for the data connection. Key internals:
  - `readReplyRaw` parses the 3-digit reply code and handles multi-line `NNN-` replies; `readReply` also prints the server text.
  - `sendCommand` sends a command + `\r\n` and reads the reply; on a negative code (lost connection) it calls `closeAll()`, which resets `loggedIn`.
  - Transfers use passive mode only: `openPassiveChannel` sends `PASV`, parses `(h1,h2,h3,h4,p1,p2)` but connects to the original `serverHost` (the IP in the reply is ignored), then `TYPE I`, then `STOR`/`RETR` expecting 150/125, streams data, closes the data channel, and reads the final 226/250.
- `cli.*`: generic `CmdLineInterface` REPL. Commands are registered with `addCmd(name, CLI_CAST(&Derived::method))` as member-function pointers taking `(char* argv[], int argc)`; `argv[0]` is the command name. Tokenizing is `strtok` on spaces (no quoting, so paths with spaces are unsupported). `quit` is built in and only stops the loop; `~FtpClientCLI()` sends QUIT if still connected. Limits: 64 commands, 16 args, 256-char line.
- `ftpcli.*`: `FtpClientCLI` subclasses `CmdLineInterface`, owns an `FtpClient`, registers commands in `initCmd()`, and does argument validation and the connected/logged-in checks before calling into `FtpClient`.
- `main.cpp`: constructs `FtpClientCLI` and calls `run()`.

To add a command: add the protocol method on `FtpClient` (using `sendCommand` and checking the expected reply code), add a `doX` handler in `FtpClientCLI`, register it in `initCmd()`, and list it in `doHelp()`.

## Quy tắc viết code
- Không thêm comment vào code khi viết hoặc sửa.
- Không xóa hay sửa comment có sẵn trừ khi tôi yêu cầu.
- Đặt tên biến, hàm, lớp rõ nghĩa để không cần comment.
