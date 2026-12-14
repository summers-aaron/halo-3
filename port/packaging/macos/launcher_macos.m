// Halo 3 macOS launcher: the bundle's CFBundleExecutable.
//
// Mirrors the Linux Easy Setup flow (port/packaging/launcher_linux.c): turn the user's retail
// Halo 3 ISO (or an extracted disc folder) into the managed files in
// ~/Library/Application Support/Halo3, then exec Contents/MacOS/halo3.
//
//   <data>/disc/                          extracted disc (ISO input only; a folder is used in place)
//   <data>/default.pe                     xex2pe <disc>/default.xex
//   <data>/shaders/halo3_shaders.pack     shaderpack --xenos --xenos-abi 5 --all
//   <data>/shaders/halo3_xenos.msl.pack   H3MS archive: MSL per Xenos module (bundled spirv-cross; see below)
//   <data>/shaders/msl-cache/msl3/        per-module MSL cache (h3_module_<hash>.metal), shared with shaders.py
//   <data>/setup.ready                    "1\n<disc path>\n" (first line is SETUP_VERSION)
//   <data>/launcher.plist                 { DiscPath, Source, SetupVersion }
//   <data>/setup.log                      tool output
//
// Command line:
//   Halo3Launcher [game args...]                  launch (setup window when needed; hold Option to re-run setup)
//   Halo3Launcher --setup-only <iso-or-dir> [--data <dir>]   headless setup, exit status 0 on success
//   Halo3Launcher --print-launch [--data <dir>]  print the game command/environment instead of launching
//   Halo3Launcher --validate-disc <path>         (test) print iso|folder <resolved path> or invalid <reason>
// The disc can also be dropped on the setup window or on the app icon (Dock / Finder "Open With";
// CFBundleDocumentTypes in Info.plist -> application:openURLs:). Every path goes through ValidateDiscInput().
// HALO3_TOOLS_DIR overrides where xiso, xex2pe and shaderpack are found (default: Contents/MacOS);
// HALO3_METAL_TOOLS_DIR overrides where spirv-cross is found (default: the tools directory).
// The game receives the MSL archive path in HALO3_METAL_MSL_ARCHIVE. (No setup-time Metal shader cache warm-up: the
// system's Metal shader cache is per executable, so a compile in this process does not reach the game; the game warms
// its own cache in the background on its first run, port/sdk/d3d/metal_pipeline.mm.)
// The game runs on the native Metal renderer only (HALO3_RENDERER=metal, HALO3_RENDERER_FALLBACK=0).

#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static NSString *const kSetupVersion = @"1";   // launcher_prepare.h SETUP_VERSION
static NSString *const kXenosAbi = @"5";       // port/shaders/xenos_spirv_abi.h XE_ABI_VERSION
static NSString *const kErrorDomain = @"Halo3Launcher";

// ---------------------------------------------------------------------------------------------
// Paths

static NSString *g_dataDir;      // effective data directory
static BOOL g_dataOverride;      // --data given: forward as HALO3_DATA

static NSString *DefaultDataDir(void) {
    NSString *home = NSHomeDirectory();
    return [home stringByAppendingPathComponent:@"Library/Application Support/Halo3"];
}

static NSString *MacOSDir(void) {
    NSString *exe = [[NSBundle mainBundle] executablePath];
    if (!exe.length) exe = [[NSProcessInfo processInfo].arguments firstObject];
    return [[exe stringByResolvingSymlinksInPath] stringByDeletingLastPathComponent];
}

static NSString *ToolsDir(void) {
    const char *env = getenv("HALO3_TOOLS_DIR");
    if (env && env[0]) return [NSString stringWithUTF8String:env];
    return MacOSDir();
}

static NSString *DataPath(NSString *name) { return [g_dataDir stringByAppendingPathComponent:name]; }
static NSString *PackPath(void) { return DataPath(@"shaders/halo3_shaders.pack"); }
static NSString *MslArchivePath(void) { return DataPath(@"shaders/halo3_xenos.msl.pack"); }

static BOOL FileExists(NSString *path) {
    BOOL dir = NO;
    return [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&dir] && !dir;
}

static BOOL DirExists(NSString *path) {
    BOOL dir = NO;
    return [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&dir] && dir;
}

static unsigned long long FileSize(NSString *path) {
    NSDictionary *attrs = [[NSFileManager defaultManager] attributesOfItemAtPath:path error:nil];
    return attrs ? [attrs fileSize] : 0;
}

// launcher_linux.c is_valid_disc_dir: default.xex and maps/mainmenu.map.
static BOOL IsValidDiscDir(NSString *dir) {
    return dir.length && DirExists(dir) && FileExists([dir stringByAppendingPathComponent:@"default.xex"]) &&
           FileExists([dir stringByAppendingPathComponent:@"maps/mainmenu.map"]);
}

// A disc folder, or its maps/ subfolder (launcher_linux.c normalize_disc_dir). nil when invalid.
static NSString *NormalizeDiscDir(NSString *path) {
    NSString *dir = [path stringByStandardizingPath];
    if (IsValidDiscDir(dir)) return dir;
    if ([[dir lastPathComponent] caseInsensitiveCompare:@"maps"] == NSOrderedSame) {
        NSString *parent = [dir stringByDeletingLastPathComponent];
        if (IsValidDiscDir(parent)) return parent;
    }
    return nil;
}

static BOOL IsIsoPath(NSString *path) {
    return [[path pathExtension] caseInsensitiveCompare:@"iso"] == NSOrderedSame && FileExists(path);
}

typedef NS_ENUM(NSInteger, DiscInputKind) { DiscInputInvalid, DiscInputIso, DiscInputFolder };

// The one validation of a user-chosen disc source (open panel, window drop, app icon, --validate-disc):
// an .iso file (any case), or a disc folder / its maps/ subfolder. *resolved is the path to set up from (the
// ISO, or the disc folder); *reason says why an input is invalid.
static DiscInputKind ValidateDiscInput(NSString *path, NSString **resolved, NSString **reason) {
    NSString *std = path.length ? [path stringByStandardizingPath] : nil;
    BOOL dir = NO;
    if (!std.length || ![[NSFileManager defaultManager] fileExistsAtPath:std isDirectory:&dir]) {
        if (reason) *reason = @"no such file or folder";
        return DiscInputInvalid;
    }
    if (!dir) {
        if (IsIsoPath(std)) {
            if (resolved) *resolved = std;
            return DiscInputIso;
        }
        if (reason) *reason = @"not an .iso file";
        return DiscInputInvalid;
    }
    NSString *disc = NormalizeDiscDir(std);
    if (disc) {
        if (resolved) *resolved = disc;
        return DiscInputFolder;
    }
    if (reason)
        *reason = FileExists([std stringByAppendingPathComponent:@"default.xex"])
                      ? @"folder has default.xex but no maps/mainmenu.map"
                      : @"folder does not contain default.xex and maps/mainmenu.map (nor does its parent as maps/)";
    return DiscInputInvalid;
}

// ---------------------------------------------------------------------------------------------
// Setup state

// The disc recorded by a completed setup, or nil when setup.ready is missing or stale.
static NSString *ReadyDiscPath(void) {
    NSString *ready = [NSString stringWithContentsOfFile:DataPath(@"setup.ready") encoding:NSUTF8StringEncoding
                                                   error:nil];
    if (!ready) return nil;
    NSArray<NSString *> *lines = [ready componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
    if (![[lines.firstObject stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]]
            isEqualToString:kSetupVersion])
        return nil;
    NSString *disc = lines.count > 1 ? lines[1] : nil;
    if (!disc.length) {
        NSDictionary *plist = [NSDictionary dictionaryWithContentsOfFile:DataPath(@"launcher.plist")];
        disc = plist[@"DiscPath"];
    }
    if (!IsValidDiscDir(disc)) return nil;
    if (!FileExists(PackPath()) || FileSize(PackPath()) == 0) return nil;
    if (FileSize(MslArchivePath()) == 0) return nil;
    return disc;
}

// ---------------------------------------------------------------------------------------------
// Tool runner

typedef void (^ProgressBlock)(double fraction, NSString *message);   // fraction in [0,1] or <0 when unknown

@interface ToolResult : NSObject
@property int status;
@property(copy) NSString *tail;   // last lines of combined stdout/stderr
@end
@implementation ToolResult
@end

static NSFileHandle *g_log;

static void LogText(NSString *text) {
    NSData *data = [text dataUsingEncoding:NSUTF8StringEncoding];
    if (g_log && data) [g_log writeData:data];
}

static ToolResult *RunTool(NSString *tool, NSArray<NSString *> *args, ProgressBlock progress, BOOL echo) {
    ToolResult *result = [ToolResult new];
    result.status = -1;
    LogText([NSString stringWithFormat:@"$ %@ %@\n", tool, [args componentsJoinedByString:@" "]]);
    if (![[NSFileManager defaultManager] isExecutableFileAtPath:tool]) {
        result.tail = [NSString stringWithFormat:@"Missing setup tool: %@", tool];
        LogText([result.tail stringByAppendingString:@"\n"]);
        return result;
    }
    NSTask *task = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:tool];
    task.arguments = args;
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = pipe;
    task.standardInput = [NSFileHandle fileHandleWithNullDevice];
    NSError *error = nil;
    if (![task launchAndReturnError:&error]) {
        result.tail = [NSString stringWithFormat:@"Could not start %@: %@", tool.lastPathComponent,
                                                 error.localizedDescription];
        LogText([result.tail stringByAppendingString:@"\n"]);
        return result;
    }

    NSMutableArray<NSString *> *tail = [NSMutableArray array];
    NSMutableData *pending = [NSMutableData data];
    NSFileHandle *reader = pipe.fileHandleForReading;
    void (^handleLine)(NSString *) = ^(NSString *line) {
        line = [line stringByReplacingOccurrencesOfString:@"\r" withString:@""];
        if (!line.length) return;
        if ([line hasPrefix:@"PROGRESS "]) {
            NSScanner *scanner = [NSScanner scannerWithString:[line substringFromIndex:9]];
            NSInteger pct = 0;
            if ([scanner scanInteger:&pct]) {
                NSString *msg = [[line substringFromIndex:9 + scanner.scanLocation]
                    stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
                if (progress) progress(MAX(0, MIN(100, pct)) / 100.0, msg);
            }
            return;
        }
        int cur = 0, tot = 0;
        if ([line hasPrefix:@"["] && sscanf(line.UTF8String, "[%d/%d]", &cur, &tot) == 2 && tot > 0) {
            if (progress) progress((double)cur / tot, line);
            return;
        }
        [tail addObject:line];
        if (tail.count > 12) [tail removeObjectAtIndex:0];
        if (progress) progress(-1, line);
    };
    for (;;) {
        NSData *chunk = [reader availableData];
        if (!chunk.length) break;
        if (g_log) [g_log writeData:chunk];
        if (echo) fwrite(chunk.bytes, 1, chunk.length, stdout), fflush(stdout);
        [pending appendData:chunk];
        const char *bytes = pending.bytes;
        NSUInteger start = 0;
        for (NSUInteger i = 0; i < pending.length; ++i) {
            if (bytes[i] != '\n') continue;
            NSString *line = [[NSString alloc] initWithBytes:bytes + start length:i - start
                                                    encoding:NSUTF8StringEncoding];
            if (line) handleLine(line);
            start = i + 1;
        }
        [pending replaceBytesInRange:NSMakeRange(0, start) withBytes:NULL length:0];
    }
    if (pending.length) {
        NSString *line = [[NSString alloc] initWithData:pending encoding:NSUTF8StringEncoding];
        if (line) handleLine(line);
    }
    [task waitUntilExit];
    result.status = task.terminationReason == NSTaskTerminationReasonExit ? task.terminationStatus : -1;
    result.tail = [tail componentsJoinedByString:@"\n"];
    LogText([NSString stringWithFormat:@"[exit %d]\n", result.status]);
    return result;
}

// ---------------------------------------------------------------------------------------------
// Setup

static NSError *SetupError(NSString *title, NSString *detail) {
    return [NSError errorWithDomain:kErrorDomain
                               code:1
                           userInfo:@{ NSLocalizedDescriptionKey : title,
                                       NSLocalizedRecoverySuggestionErrorKey : detail ?: @"" }];
}

// The alert shown for every rejected disc source (open panel, window drop, app icon).
static NSError *InvalidDiscError(void) {
    return SetupError(@"Invalid Halo 3 Disc", @"Select a Halo 3 .iso file, or an extracted disc folder that "
                                              @"contains default.xex and maps/mainmenu.map.");
}

static NSString *ToolPath(NSString *name) { return [ToolsDir() stringByAppendingPathComponent:name]; }

static BOOL ReplaceItem(NSString *from, NSString *to, NSError **error) {
    NSFileManager *fm = [NSFileManager defaultManager];
    if ([fm fileExistsAtPath:to] && ![fm removeItemAtPath:to error:error]) return NO;
    return [fm moveItemAtPath:from toPath:to error:error];
}

// Maps each step's progress into an overall range for the UI.
static ProgressBlock StageProgress(ProgressBlock progress, NSString *label, double lo, double hi) {
    if (!progress) return nil;
    return ^(double fraction, NSString *message) {
        progress(fraction < 0 ? -1 : lo + fraction * (hi - lo),
                 message.length ? [NSString stringWithFormat:@"%@ — %@", label, message] : label);
    };
}

// ---------------------------------------------------------------------------------------------
// Metal shader step: Xenos SPIR-V pack (H3SP v3, ABI 5) -> MSL source archive (H3MS v1).
//
// End users have neither Xcode nor the Metal toolchain, so setup only translates SPIR-V to MSL with the
// bundled spirv-cross; the Metal backend compiles each function lazily with -[MTLDevice
// newLibraryWithSource:options:] (languageVersion 3.0, preserveInvariance YES) and may cache pipelines in an
// MTLBinaryArchive. port/tools/metal/shaders.py --msl-archive writes the identical format (and its module
// doc describes the binding model). All integers little endian:
//
//   struct h3_msl_archive_header {      // 64 bytes at offset 0
//       uint32_t magic;                 // 'H3MS' = 0x534D3348
//       uint32_t version;               // 1
//       uint32_t header_size;           // 64
//       uint32_t entry_count;
//       uint32_t entry_offset;          // 64
//       uint32_t entry_size;            // 32
//       uint32_t blob_offset;           // entry_offset + entry_count * entry_size
//       uint32_t xenos_abi;             // 5
//       uint64_t file_size;
//       uint32_t source_pack_crc;       // H3SP header word 21 (table CRC) of the pack it was built from
//       uint32_t entry_table_crc;       // zlib crc32 of the entry table
//       uint32_t msl_version;           // 30000 (spirv-cross --msl-version)
//       uint32_t content_revision;      // kMslArchiveRevision (3: tessellation evaluation modules included;
//                                       // 0 in older archives, which the launcher re-translates before launching)
//       uint32_t reserved[2];           // 0
//   };
//   struct h3_msl_archive_entry {       // 32 bytes, sorted by ascending hash (binary search)
//       uint64_t hash;                  // (hash_hi << 32) | hash_lo of the H3SP module record
//       uint32_t offset;                // from blob_offset
//       uint32_t compressed_size;       // zlib stream (with zlib header, as compress2)
//       uint32_t size;                  // UTF-8 MSL text size
//       uint32_t crc;                   // zlib crc32 of the MSL text
//       uint32_t stage;                 // SPIR-V execution model: 0 vertex, 2 tessellation evaluation
//                                       // (a post-tessellation vertex function), 4 fragment, 5 kernel
//       uint32_t reserved;              // 0
//   };
// Each text defines exactly one entry function named h3_module_<016llx hash>. Geometry and tessellation
// control modules are absent (no Metal stage; the game's factor kernel does the tessellation helpers' work);
// modules spirv-cross could not translate are absent and listed in <archive>.failures.txt.

static NSString *const kMslCacheTag = @"msl3";   // shaders.py CACHE_TAG (bump when flags or post-processing change)
static const uint32_t kMslArchiveRevision = 3;   // shaders.py MSL_CONTENT_REVISION (header content_revision)
// Keep identical to SPIRV_CROSS_FLAGS in port/tools/metal/shaders.py.
static NSArray<NSString *> *SpirvCrossFlags(void) {
    return @[ @"--msl", @"--msl-version", @"30000", @"--msl-argument-buffers", @"--msl-argument-buffer-tier", @"1",
              @"--msl-decoration-binding", @"--msl-force-active-argument-buffer-resources" ];
}

typedef int (*ZUncompressFn)(uint8_t *, unsigned long *, const uint8_t *, unsigned long);
typedef int (*ZCompress2Fn)(uint8_t *, unsigned long *, const uint8_t *, unsigned long, int);
typedef unsigned long (*ZCompressBoundFn)(unsigned long);
typedef unsigned long (*ZCrc32Fn)(unsigned long, const uint8_t *, unsigned int);
static ZUncompressFn z_uncompress;
static ZCompress2Fn z_compress2;
static ZCompressBoundFn z_compressBound;
static ZCrc32Fn z_crc32;

// The system libz (always in the dyld shared cache), resolved at runtime so the launcher build stays -framework Cocoa.
static BOOL LoadZlib(void) {
    static void *lib;
    if (!lib) lib = dlopen("/usr/lib/libz.1.dylib", RTLD_LAZY | RTLD_LOCAL);
    if (!lib) return NO;
    z_uncompress = (ZUncompressFn)dlsym(lib, "uncompress");
    z_compress2 = (ZCompress2Fn)dlsym(lib, "compress2");
    z_compressBound = (ZCompressBoundFn)dlsym(lib, "compressBound");
    z_crc32 = (ZCrc32Fn)dlsym(lib, "crc32");
    return z_uncompress && z_compress2 && z_compressBound && z_crc32;
}

static uint32_t Crc(const void *bytes, size_t size) { return (uint32_t)z_crc32(0, bytes, (unsigned int)size); }

static void PutU32(NSMutableData *d, uint32_t v) { [d appendBytes:&v length:4]; }
static void PutU64(NSMutableData *d, uint64_t v) { [d appendBytes:&v length:8]; }

@interface MslModule : NSObject
@property uint32_t index, model;
@property uint64_t key;
@property(copy) NSString *name, *entry;
@property(strong) NSData *spirv;
@property(copy) NSString *error;   // nil on success
@end
@implementation MslModule
@end

// SPIR-V OpEntryPoint: execution model and name. NO when the module has none.
static BOOL SpirvEntryPoint(NSData *spv, uint32_t *model, NSString **name) {
    const uint8_t *b = spv.bytes;
    size_t size = spv.length, offset = 20;
    while (offset + 4 <= size) {
        uint32_t word;
        memcpy(&word, b + offset, 4);
        size_t end = offset + (size_t)(word >> 16) * 4;
        if (end <= offset || end > size) break;
        if ((word & 0xffff) == 15 && end >= offset + 12) {
            memcpy(model, b + offset + 4, 4);
            *name = [[NSString alloc] initWithBytes:b + offset + 12 length:strnlen((const char *)b + offset + 12, end - offset - 12)
                                           encoding:NSUTF8StringEncoding];
            return *name != nil;
        }
        offset = end;
    }
    return NO;
}

// Reads and validates an H3SP v3 ABI 5 pack (same checks as shaders.py modules()). nil with *why on error.
static NSArray<MslModule *> *ReadXenosPack(NSString *path, uint32_t *packCrc, NSUInteger *skipped, NSString **why) {
    NSData *data = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    const uint8_t *p = data.bytes;
    uint32_t h[22];
    if (data.length < sizeof h) return *why = @"The shader pack is missing or truncated.", nil;
    memcpy(h, p, sizeof h);
    if (h[0] != 0x50533348 || h[1] != 3) return *why = @"Expected an H3SP v3 SPIR-V shader pack.", nil;
    if (h[4] != (uint32_t)kXenosAbi.intValue)
        return *why = [NSString stringWithFormat:@"Xenos shader ABI %u is not supported by Metal (need %@).", h[4], kXenosAbi], nil;
    uint64_t header = h[2], length = h[3], count = h[5], table = h[6], blob = h[20];
    if (length != data.length || !(88 <= header && header <= table && table + count * 24 <= blob && blob <= length))
        return *why = @"Invalid shader pack offsets.", nil;
    if (h[19] != length - blob || Crc(p + header, blob - header) != h[21])
        return *why = @"Invalid shader pack table CRC.", nil;
    *packCrc = h[21];
    NSMutableArray<MslModule *> *mods = [NSMutableArray array];
    NSMutableSet<NSNumber *> *seen = [NSMutableSet set];
    *skipped = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t r[6];
        memcpy(r, p + table + i * 24, sizeof r);
        if ((uint64_t)r[0] + r[1] > length - blob) return *why = [NSString stringWithFormat:@"Module %u exceeds the pack.", i], nil;
        NSMutableData *spv = [NSMutableData dataWithLength:r[2]];
        unsigned long size = r[2];
        if (z_uncompress(spv.mutableBytes, &size, p + blob + r[0], r[1]) != 0 || size != r[2] || Crc(spv.bytes, size) != r[3] ||
            size < 20 || memcmp(spv.bytes, "\x03\x02\x23\x07", 4) != 0)
            return *why = [NSString stringWithFormat:@"Invalid SPIR-V module %u.", i], nil;
        uint32_t model = 0;
        NSString *entry = nil;
        if (!SpirvEntryPoint(spv, &model, &entry)) return *why = [NSString stringWithFormat:@"Module %u has no entry point.", i], nil;
        if (model == 1 || model == 3) {   // tessellation control, geometry: no Metal stage
            ++*skipped;
            continue;
        }
        if (model != 0 && model != 2 && model != 4 && model != 5)
            return *why = [NSString stringWithFormat:@"Module %u has unsupported execution model %u.", i, model], nil;
        uint64_t key = ((uint64_t)r[5] << 32) | r[4];
        if ([seen containsObject:@(key)]) continue;
        [seen addObject:@(key)];
        MslModule *m = [MslModule new];
        m.index = i, m.model = model, m.key = key, m.entry = entry, m.spirv = spv;
        m.name = [NSString stringWithFormat:@"h3_module_%016llx", (unsigned long long)key];
        [mods addObject:m];
    }
    return mods;
}

static const char *SpirvStageName(uint32_t model) {
    return model == 0 ? "vert" : model == 2 ? "tese" : model == 4 ? "frag" : "comp";
}

// Text fix-ups of spirv-cross output; keep identical to postprocess() in port/tools/metal/shaders.py (the archives
// both write must match byte for byte). SPIRV-Cross emits its NoContraction helpers (spvFMul/spvFAdd/spvFSub, ...)
// as [[clang::optnone]] functions so the compiler cannot fuse them; optnone also forces a real call and register
// spills for every multiply/add (~5x slower Xenos fragment shaders on Apple GPUs). The helpers already spell the
// exact operation (fma(l, r, 0), ...), which the compiler may not contract or fold without fast math, so plain
// inline keeps the same results.
static NSString *PostprocessMsl(NSString *msl) {
    return [msl stringByReplacingOccurrencesOfString:@"[[clang::optnone]]" withString:@"inline"];
}

// Runs spirv-cross for one module into the cache (atomic). Returns nil on success, else the error text.
static NSString *TranslateModule(NSString *spirvCross, MslModule *m, NSString *cacheDir, NSString *workDir) {
    NSString *cached = [cacheDir stringByAppendingPathComponent:[m.name stringByAppendingPathExtension:@"metal"]];
    if (FileSize(cached) > 0) return nil;
    NSString *spv = [workDir stringByAppendingPathComponent:[m.name stringByAppendingPathExtension:@"spv"]];
    NSString *out = [workDir stringByAppendingPathComponent:[m.name stringByAppendingPathExtension:@"metal"]];
    NSString *log = [workDir stringByAppendingPathComponent:[m.name stringByAppendingPathExtension:@"log"]];
    if (![m.spirv writeToFile:spv atomically:NO]) return @"cannot write the SPIR-V scratch file";
    NSMutableArray<NSString *> *args = [NSMutableArray arrayWithObjects:spirvCross, spv, nil];
    [args addObjectsFromArray:SpirvCrossFlags()];
    [args addObjectsFromArray:@[ @"--rename-entry-point", m.entry, m.name, @(SpirvStageName(m.model)), @"--output", out ]];
    char **argv = calloc(args.count + 1, sizeof(char *));
    for (NSUInteger i = 0; i < args.count; ++i) argv[i] = (char *)args[i].fileSystemRepresentation;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, log.fileSystemRepresentation, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&fa, 1, 2);
    pid_t pid = 0;
    int rc = posix_spawn(&pid, argv[0], &fa, NULL, argv, environ), status = 0;
    posix_spawn_file_actions_destroy(&fa);
    free(argv);
    if (rc == 0) while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    NSFileManager *fm = [NSFileManager defaultManager];
    [fm removeItemAtPath:spv error:nil];
    NSString *text = [NSString stringWithContentsOfFile:log encoding:NSUTF8StringEncoding error:nil] ?: @"";
    [fm removeItemAtPath:log error:nil];
    if (rc != 0) return [NSString stringWithFormat:@"cannot start spirv-cross: %s", strerror(rc)];
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 || FileSize(out) == 0) {
        [fm removeItemAtPath:out error:nil];
        text = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        return text.length ? [@"spirv-cross: " stringByAppendingString:text]
                           : [NSString stringWithFormat:@"spirv-cross: exit status %d", status];
    }
    // The same post-processing as shaders.py postprocess() (PostprocessMsl), before the text enters the cache.
    NSError *fsError = nil;
    NSString *msl = [NSString stringWithContentsOfFile:out encoding:NSUTF8StringEncoding error:&fsError];
    if (!msl) {
        [fm removeItemAtPath:out error:nil];
        return [@"cannot read the spirv-cross output: " stringByAppendingString:fsError.localizedDescription ?: @"?"];
    }
    NSString *fixed = PostprocessMsl(msl);
    if (![fixed isEqualToString:msl] && ![fixed writeToFile:out atomically:NO encoding:NSUTF8StringEncoding error:&fsError]) {
        [fm removeItemAtPath:out error:nil];
        return fsError.localizedDescription ?: @"cannot write the post-processed shader";
    }
    if (!ReplaceItem(out, cached, &fsError)) return fsError.localizedDescription ?: @"cannot publish the cache entry";
    return nil;
}

static BOOL WriteMslArchive(NSString *path, NSArray<MslModule *> *mods, NSString *cacheDir, uint32_t packCrc, NSString **why) {
    NSArray<MslModule *> *sorted = [mods sortedArrayUsingComparator:^NSComparisonResult(MslModule *a, MslModule *b) {
        return a.key < b.key ? NSOrderedAscending : a.key > b.key ? NSOrderedDescending : NSOrderedSame;
    }];
    NSMutableData *entries = [NSMutableData data], *blob = [NSMutableData data];
    for (MslModule *m in sorted) {
        NSString *src = [cacheDir stringByAppendingPathComponent:[m.name stringByAppendingPathExtension:@"metal"]];
        NSData *text = [NSData dataWithContentsOfFile:src];
        if (!text.length) return *why = [@"Missing translated shader " stringByAppendingString:src], NO;
        unsigned long packed = z_compressBound(text.length);
        NSMutableData *z = [NSMutableData dataWithLength:packed];
        if (z_compress2(z.mutableBytes, &packed, text.bytes, text.length, 6) != 0) return *why = @"zlib compression failed", NO;
        PutU64(entries, m.key);
        PutU32(entries, (uint32_t)blob.length);
        PutU32(entries, (uint32_t)packed);
        PutU32(entries, (uint32_t)text.length);
        PutU32(entries, Crc(text.bytes, text.length));
        PutU32(entries, m.model);
        PutU32(entries, 0);
        [blob appendBytes:z.bytes length:packed];
    }
    if (64 + (uint64_t)entries.length + blob.length > UINT32_MAX) return *why = @"MSL archive exceeds 4 GiB", NO;
    NSMutableData *file = [NSMutableData data];
    uint32_t blobOffset = 64 + (uint32_t)entries.length;
    PutU32(file, 0x534D3348), PutU32(file, 1), PutU32(file, 64), PutU32(file, (uint32_t)sorted.count);
    PutU32(file, 64), PutU32(file, 32), PutU32(file, blobOffset), PutU32(file, (uint32_t)kXenosAbi.intValue);
    PutU64(file, (uint64_t)blobOffset + blob.length);
    PutU32(file, packCrc), PutU32(file, Crc(entries.bytes, entries.length)), PutU32(file, 30000);
    PutU32(file, kMslArchiveRevision), PutU32(file, 0), PutU32(file, 0);
    [file appendData:entries];
    [file appendData:blob];
    NSString *tmp = [path stringByAppendingString:@".tmp"];
    NSError *fsError = nil;
    if (![file writeToFile:tmp options:0 error:&fsError] || !ReplaceItem(tmp, path, &fsError))
        return *why = fsError.localizedDescription ?: @"cannot write the MSL archive", NO;
    return YES;
}

// Run after shaderpack produced the Xenos SPIR-V pack: writes <data>/shaders/halo3_xenos.msl.pack.
static BOOL runMetalShaderStep(NSString *disc, NSString *pe, NSString *spirvPack, ProgressBlock progress, BOOL echo,
                               NSError **error) {
    (void)disc, (void)pe;
    NSDate *start = [NSDate date];
    const char *toolsEnv = getenv("HALO3_METAL_TOOLS_DIR");
    NSString *toolsDir = toolsEnv && toolsEnv[0] ? @(toolsEnv) : ToolsDir();
    NSString *spirvCross = [toolsDir stringByAppendingPathComponent:@"spirv-cross"];
    LogText([NSString stringWithFormat:@"Metal shaders: %@ -> %@ (spirv-cross %@)\n", spirvPack, MslArchivePath(), spirvCross]);
    if (![[NSFileManager defaultManager] isExecutableFileAtPath:spirvCross]) {
        *error = SetupError(@"Metal Shader Translation Failed",
                            [NSString stringWithFormat:@"Missing setup tool: %@ (reinstall Halo 3).", spirvCross]);
        return NO;
    }
    if (!LoadZlib()) {
        *error = SetupError(@"Metal Shader Translation Failed", @"Cannot load the system zlib (/usr/lib/libz.1.dylib).");
        return NO;
    }
    uint32_t packCrc = 0;
    NSUInteger skipped = 0;
    NSString *why = nil;
    NSArray<MslModule *> *mods = ReadXenosPack(spirvPack, &packCrc, &skipped, &why);
    if (!mods) {
        *error = SetupError(@"Metal Shader Translation Failed", why);
        return NO;
    }
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *cacheDir = [DataPath(@"shaders/msl-cache") stringByAppendingPathComponent:kMslCacheTag];
    NSString *workDir = DataPath(@"shaders/msl-work.tmp");
    [fm removeItemAtPath:workDir error:nil];
    NSError *fsError = nil;
    if (![fm createDirectoryAtPath:cacheDir withIntermediateDirectories:YES attributes:nil error:&fsError] ||
        ![fm createDirectoryAtPath:workDir withIntermediateDirectories:YES attributes:nil error:&fsError]) {
        *error = SetupError(@"Cannot Create the Shader Cache", fsError.localizedDescription);
        return NO;
    }
    ProgressBlock stage = StageProgress(progress, @"Translating Shaders for Metal", 0.95, 0.995);
    NSUInteger total = mods.count;
    __block NSUInteger done = 0;
    NSLock *lock = [NSLock new];
    dispatch_apply(total, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^(size_t i) {
        @autoreleasepool {
            MslModule *m = mods[i];
            m.error = TranslateModule(spirvCross, m, cacheDir, workDir);
            m.spirv = nil;
            [lock lock];
            NSUInteger n = ++done;
            [lock unlock];
            if (n % 64 == 0 || n == total) {
                if (stage) stage((double)n / total, [NSString stringWithFormat:@"%lu/%lu", (unsigned long)n, (unsigned long)total]);
                if (echo) printf("[%lu/%lu] Metal shaders\n", (unsigned long)n, (unsigned long)total), fflush(stdout);
            }
        }
    });
    [fm removeItemAtPath:workDir error:nil];

    NSMutableArray<MslModule *> *ok = [NSMutableArray array];
    NSMutableString *report = [NSMutableString string];
    for (MslModule *m in mods) {
        if (!m.error) [ok addObject:m];
        else [report appendFormat:@"%@\tindex=%u\tstage=%s\tstep=translate\n    %@\n", m.name, m.index, SpirvStageName(m.model),
                                  [m.error stringByReplacingOccurrencesOfString:@"\n" withString:@"\n    "]];
    }
    NSUInteger failed = total - ok.count;
    NSString *reportPath = [MslArchivePath() stringByAppendingString:@".failures.txt"];
    [[NSString stringWithFormat:@"# %lu failures of %lu unique modules\n%@", (unsigned long)failed, (unsigned long)total, report]
        writeToFile:reportPath atomically:YES encoding:NSUTF8StringEncoding error:nil];
    NSString *summary = [NSString stringWithFormat:@"Metal shaders: %lu modules, %lu translated, %lu failed, %lu skipped "
                                                   @"(geometry/tessellation control), %.1fs\n",
                                                   (unsigned long)total, (unsigned long)ok.count, (unsigned long)failed,
                                                   (unsigned long)skipped, -[start timeIntervalSinceNow]];
    LogText(summary);
    if (echo) fputs(summary.UTF8String, stdout);
    // Tolerate a few untranslatable modules (those draws are skipped); refuse a mostly broken translation.
    if (!ok.count || failed * 20 > total) {
        *error = SetupError(@"Metal Shader Translation Failed",
                            [NSString stringWithFormat:@"%lu of %lu shaders could not be translated. See %@.",
                                                       (unsigned long)failed, (unsigned long)total, reportPath]);
        return NO;
    }
    if (!WriteMslArchive(MslArchivePath(), ok, cacheDir, packCrc, &why)) {
        *error = SetupError(@"Cannot Save the Metal Shaders", why);
        return NO;
    }
    return YES;
}

// The MSL archive's content_revision (0: an archive written before the field existed, or none).
static uint32_t MslArchiveRevision(void) {
    NSFileHandle *file = [NSFileHandle fileHandleForReadingAtPath:MslArchivePath()];
    NSData *head = [file readDataOfLength:64];
    [file closeFile];
    uint32_t magic = 0, revision = 0;
    if (head.length < 64) return 0;
    memcpy(&magic, head.bytes, 4);
    memcpy(&revision, (const uint8_t *)head.bytes + 52, 4);
    return magic == 0x534D3348 ? revision : 0;
}

// An archive from an older setup lacks modules the game now draws (revision 3: the water's tessellation evaluation
// shaders): it is translated again from the installed SPIR-V pack before launching (seconds, no disc access). On
// failure the old archive stays and the game runs without those modules.
static void RefreshMslArchive(void) {
    if (MslArchiveRevision() >= kMslArchiveRevision || FileSize(PackPath()) == 0) return;
    NSError *error = nil;
    if (!runMetalShaderStep(nil, nil, PackPath(), nil, NO, &error))
        fprintf(stderr, "Halo3Launcher: could not update the Metal shaders: %s\n",
                error.localizedRecoverySuggestion.UTF8String ?: error.localizedDescription.UTF8String ?: "?");
}

// Returns the disc path recorded in setup.ready, or nil with *error set.
static NSString *PerformSetup(NSString *input, ProgressBlock progress, BOOL echo, NSError **error) {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSError *fsError = nil;
    if (![fm createDirectoryAtPath:DataPath(@"shaders") withIntermediateDirectories:YES attributes:nil
                             error:&fsError]) {
        *error = SetupError(@"Cannot Create the Data Folder", fsError.localizedDescription);
        return nil;
    }
    g_log = nil;
    NSString *logPath = DataPath(@"setup.log");
    if ([@"" writeToFile:logPath atomically:NO encoding:NSUTF8StringEncoding error:nil])
        g_log = [NSFileHandle fileHandleForWritingAtPath:logPath];
    LogText([NSString stringWithFormat:@"Halo 3 setup: %@\nData: %@\nTools: %@\n", input, g_dataDir, ToolsDir()]);

    // Invalidate the previous setup before touching its files.
    [fm removeItemAtPath:DataPath(@"setup.ready") error:nil];

    NSString *source = [input stringByStandardizingPath];
    NSString *disc = nil;
    BOOL isIso = IsIsoPath(source);
    if (isIso) {
        NSString *tmp = DataPath(@"disc.tmp");
        [fm removeItemAtPath:tmp error:nil];
        if (![fm createDirectoryAtPath:tmp withIntermediateDirectories:YES attributes:nil error:&fsError]) {
            *error = SetupError(@"Cannot Create the Disc Folder", fsError.localizedDescription);
            return nil;
        }
        ToolResult *r = RunTool(ToolPath(@"xiso"), @[ @"extract", @"--progress", source, tmp ],
                                StageProgress(progress, @"Extracting Halo 3 ISO", 0.0, 0.55), echo);
        if (r.status != 0 || !IsValidDiscDir(tmp)) {
            *error = SetupError(@"ISO Extraction Failed",
                                r.status != 0 && r.tail.length
                                    ? r.tail
                                    : @"Select a retail Halo 3 Xbox 360 ISO with default.xex and maps/mainmenu.map.");
            return nil;
        }
        disc = DataPath(@"disc");
        if (!ReplaceItem(tmp, disc, &fsError)) {
            *error = SetupError(@"Cannot Publish the Disc Folder", fsError.localizedDescription);
            return nil;
        }
    } else {
        disc = NormalizeDiscDir(source);
        if (!disc) {
            *error = SetupError(@"Invalid Halo 3 Disc",
                                @"Select a Halo 3 ISO, or an extracted disc folder with default.xex and "
                                @"maps/mainmenu.map.");
            return nil;
        }
    }

    double base = isIso ? 0.55 : 0.0;
    NSString *pe = DataPath(@"default.pe"), *peTmp = DataPath(@"default.pe.tmp");
    [fm removeItemAtPath:peTmp error:nil];
    ToolResult *r = RunTool(ToolPath(@"xex2pe"), @[ [disc stringByAppendingPathComponent:@"default.xex"], peTmp ],
                            StageProgress(progress, @"Unpacking default.xex", base, base + 0.03), echo);
    if (r.status != 0 || FileSize(peTmp) == 0 || !ReplaceItem(peTmp, pe, &fsError)) {
        *error = SetupError(@"XEX Unpack Failed", r.status != 0 && r.tail.length
                                                      ? r.tail
                                                      : @"Failed to unpack a valid retail executable. See setup.log.");
        return nil;
    }

    NSString *pack = PackPath(), *packTmp = [pack stringByAppendingString:@".tmp"];
    NSString *manifestTmp = [packTmp stringByAppendingString:@".tsv"];
    [fm removeItemAtPath:packTmp error:nil];
    [fm removeItemAtPath:manifestTmp error:nil];
    NSString *jobs = [NSString stringWithFormat:@"%lu", (unsigned long)MAX(1, [NSProcessInfo processInfo].activeProcessorCount)];
    r = RunTool(ToolPath(@"shaderpack"),
                @[ @"--xenos", @"--xenos-abi", kXenosAbi, @"--all", @"--progress", @"--executable", pe, @"--maps-dir",
                   [disc stringByAppendingPathComponent:@"maps"], @"--out", packTmp, @"-j", jobs ],
                StageProgress(progress, @"Compiling Xbox 360 Shaders", base + 0.03, 0.95), echo);
    if (r.status != 0 || FileSize(packTmp) == 0 || !ReplaceItem(packTmp, pack, &fsError)) {
        *error = SetupError(@"Shader Compilation Failed",
                            r.status != 0 && r.tail.length ? r.tail
                                                           : @"Could not compile Xbox 360 shaders. See setup.log.");
        return nil;
    }
    if (FileExists(manifestTmp)) ReplaceItem(manifestTmp, [pack stringByAppendingString:@".tsv"], nil);

    if (!runMetalShaderStep(disc, pe, pack, progress, echo, error)) return nil;

    NSDictionary *plist = @{ @"DiscPath" : disc, @"Source" : source, @"SetupVersion" : kSetupVersion };
    NSString *ready = [NSString stringWithFormat:@"%@\n%@\n", kSetupVersion, disc];
    if (![plist writeToURL:[NSURL fileURLWithPath:DataPath(@"launcher.plist")] error:&fsError] ||
        ![ready writeToFile:DataPath(@"setup.ready") atomically:YES encoding:NSUTF8StringEncoding error:&fsError]) {
        *error = SetupError(@"Cannot Save the Setup", fsError.localizedDescription);
        return nil;
    }
    LogText(@"Setup complete.\n");
    [g_log closeFile];
    g_log = nil;
    if (progress) progress(1.0, @"Ready to play");
    return disc;
}

// ---------------------------------------------------------------------------------------------
// Launch

static BOOL IsLauncherArg(NSString *arg) {
    return [arg hasPrefix:@"-psn_"] || [arg isEqualToString:@"-NSDocumentRevisionsDebugMode"];
}

// Configures the environment for halo3 and builds its argv (forwarded launcher args).
static NSArray<NSString *> *PrepareLaunch(NSString *disc, NSArray<NSString *> *gameArgs) {
    setenv("HALO3_DISC", disc.fileSystemRepresentation, 1);
    if (g_dataOverride) setenv("HALO3_DATA", g_dataDir.fileSystemRepresentation, 1);
    else unsetenv("HALO3_DATA");
    // The app runs the native Metal renderer only (no Vulkan loader or MoltenVK bundled), with no fallback.
    setenv("HALO3_RENDERER", "metal", 0);
    setenv("HALO3_RENDERER_FALLBACK", "0", 1);
    setenv("HALO3_METAL_MSL_ARCHIVE", MslArchivePath().fileSystemRepresentation, 1);
    NSMutableArray *argv = [NSMutableArray arrayWithObject:[MacOSDir() stringByAppendingPathComponent:@"halo3"]];
    for (NSString *arg in gameArgs)
        if (!IsLauncherArg(arg)) [argv addObject:arg];
    return argv;
}

// Replaces this process with the game. Returns only on failure.
static NSString *ExecGame(NSArray<NSString *> *argv) {
    char **cargv = calloc(argv.count + 1, sizeof(char *));
    for (NSUInteger i = 0; i < argv.count; ++i) cargv[i] = strdup([argv[i] fileSystemRepresentation]);
    fflush(NULL);
    execve(cargv[0], cargv, environ);
    NSString *message = [NSString stringWithFormat:@"%s: %s", cargv[0], strerror(errno)];
    for (NSUInteger i = 0; i < argv.count; ++i) free(cargv[i]);
    free(cargv);
    return message;
}

// ---------------------------------------------------------------------------------------------
// UI

@protocol DiscDropTarget
- (BOOL)canAcceptDiscDrop;
- (void)openDiscURLs:(NSArray<NSURL *> *)urls fromAppIcon:(BOOL)fromAppIcon;
@end

static NSArray<NSURL *> *DraggedFileURLs(id<NSDraggingInfo> info) {
    return [info.draggingPasteboard readObjectsForClasses:@[ [NSURL class] ]
                                                  options:@{ NSPasteboardURLReadingFileURLsOnlyKey : @YES }]
               ?: @[];
}

// The setup window's content view: a file-URL drop target that highlights while a valid disc is dragged over it.
@interface DiscDropView : NSView
@property(weak) id<DiscDropTarget> target;
@property(nonatomic) BOOL highlighted;
@end

@implementation DiscDropView

- (void)setHighlighted:(BOOL)highlighted {
    if (_highlighted == highlighted) return;
    _highlighted = highlighted;
    self.needsDisplay = YES;
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    NSArray<NSURL *> *urls = DraggedFileURLs(sender);
    if (!urls.count || ![self.target canAcceptDiscDrop]) {
        self.highlighted = NO;
        return NSDragOperationNone;
    }
    // Invalid items are still accepted so the drop explains why (the same alert as the open panel).
    self.highlighted = urls.count == 1 && ValidateDiscInput(urls[0].path, NULL, NULL) != DiscInputInvalid;
    return NSDragOperationCopy;
}

- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    return [self.target canAcceptDiscDrop] ? NSDragOperationCopy : NSDragOperationNone;
}

- (void)draggingExited:(id<NSDraggingInfo>)sender { self.highlighted = NO; }

- (BOOL)prepareForDragOperation:(id<NSDraggingInfo>)sender { return [self.target canAcceptDiscDrop]; }

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    self.highlighted = NO;
    NSArray<NSURL *> *urls = DraggedFileURLs(sender);
    if (!urls.count) return NO;
    // Let the drag session finish before a sheet (alert) can appear.
    dispatch_async(dispatch_get_main_queue(), ^{ [self.target openDiscURLs:urls fromAppIcon:NO]; });
    return YES;
}

- (void)draggingEnded:(id<NSDraggingInfo>)sender { self.highlighted = NO; }

- (void)drawRect:(NSRect)dirtyRect {
    [super drawRect:dirtyRect];
    if (!self.highlighted) return;
    NSBezierPath *path = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 3, 3) xRadius:8 yRadius:8];
    [[[NSColor controlAccentColor] colorWithAlphaComponent:0.10] setFill];
    [path fill];
    path.lineWidth = 3;
    [[NSColor controlAccentColor] setStroke];
    [path stroke];
}

@end

@interface LauncherDelegate : NSObject <NSApplicationDelegate, NSOpenSavePanelDelegate, NSWindowDelegate, DiscDropTarget>
@property(strong) NSArray<NSString *> *gameArgs;
@property BOOL autoLaunch;                       // launch the game at startup when setup is ready (no Option key)
@property BOOL launched;                         // applicationDidFinishLaunching ran
@property BOOL documentDelivered;                // the app was opened with a disc (app icon / Open With)
@property(strong) NSMutableArray<NSURL *> *pendingURLs;   // documents delivered before launch finished
@property(strong) NSWindow *window;
@property(strong) NSTextField *status;
@property(strong) NSProgressIndicator *bar;
@property(strong) NSTextView *log;
@property(strong) NSButton *chooseButton;
@property(strong) NSButton *playButton;
@property BOOL busy;
@end

@implementation LauncherDelegate

- (void)buildMenu {
    NSMenu *bar = [NSMenu new];
    NSMenuItem *appItem = [NSMenuItem new];
    [bar addItem:appItem];
    NSMenu *app = [[NSMenu alloc] initWithTitle:@"Halo 3"];
    [app addItemWithTitle:@"Run Setup Again…" action:@selector(chooseDisc:) keyEquivalent:@"r"].target = self;
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:@"Quit Halo 3" action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = app;
    [NSApp setMainMenu:bar];
}

- (NSTextField *)label:(NSString *)text frame:(NSRect)frame font:(NSFont *)font {
    NSTextField *label = [NSTextField labelWithString:text];
    label.frame = frame;
    label.font = font;
    label.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [self.window.contentView addSubview:label];
    return label;
}

- (void)buildWindow {
    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 560, 330)
                                              styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                                        NSWindowStyleMaskMiniaturizable
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    self.window.title = @"Halo 3 Setup";
    self.window.delegate = self;
    self.window.releasedWhenClosed = NO;
    DiscDropView *drop = [[DiscDropView alloc] initWithFrame:NSMakeRect(0, 0, 560, 330)];
    drop.target = self;
    [drop registerForDraggedTypes:@[ NSPasteboardTypeFileURL ]];
    self.window.contentView = drop;
    [self label:@"Halo 3 — First-Time Setup" frame:NSMakeRect(20, 285, 520, 26)
           font:[NSFont boldSystemFontOfSize:18]];
    NSTextField *info = [self label:@"Select your Halo 3 Xbox 360 ISO or an extracted disc folder (with default.xex). "
                                    @"The game files stay on this Mac in ~/Library/Application Support/Halo3."
                              frame:NSMakeRect(20, 240, 520, 40)
                               font:[NSFont systemFontOfSize:12]];
    info.lineBreakMode = NSLineBreakByWordWrapping;
    info.maximumNumberOfLines = 3;

    self.status = [self label:@"" frame:NSMakeRect(20, 212, 520, 20) font:[NSFont systemFontOfSize:12]];
    self.bar = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(20, 192, 520, 16)];
    self.bar.indeterminate = NO;
    self.bar.minValue = 0;
    self.bar.maxValue = 1;
    [self.window.contentView addSubview:self.bar];

    NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(20, 72, 520, 112)];
    scroll.hasVerticalScroller = YES;
    scroll.borderType = NSBezelBorder;
    self.log = [[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 520, 112)];
    self.log.editable = NO;
    self.log.font = [NSFont monospacedSystemFontOfSize:10 weight:NSFontWeightRegular];
    self.log.autoresizingMask = NSViewWidthSizable;
    scroll.documentView = self.log;
    [self.window.contentView addSubview:scroll];
    NSTextField *hint = [self label:@"or drag your Halo 3 ISO or disc folder here" frame:NSMakeRect(20, 52, 520, 16)
                               font:[NSFont systemFontOfSize:11]];
    hint.textColor = [NSColor secondaryLabelColor];

    self.chooseButton = [NSButton buttonWithTitle:@"Select Halo 3 ISO or Disc Folder…" target:self
                                           action:@selector(chooseDisc:)];
    self.chooseButton.frame = NSMakeRect(20, 16, 280, 32);
    self.chooseButton.keyEquivalent = @"\r";
    [self.window.contentView addSubview:self.chooseButton];
    self.playButton = [NSButton buttonWithTitle:@"Play" target:self action:@selector(play:)];
    self.playButton.frame = NSMakeRect(440, 16, 100, 32);
    [self.window.contentView addSubview:self.playButton];
    [self refreshButtons];
    [self.window center];
}

- (void)refreshButtons {
    self.chooseButton.enabled = !self.busy;
    self.playButton.enabled = !self.busy && ReadyDiscPath() != nil;
    self.status.stringValue = self.busy ? self.status.stringValue
                                        : (ReadyDiscPath() ? @"Setup complete. Press Play, or choose another disc."
                                                           : @"Setup required.");
}

- (void)showWindow {
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}

- (void)applicationWillFinishLaunching:(NSNotification *)note {
    [self buildMenu];
    [self buildWindow];
}

// Documents (app icon drop, Finder "Open With") arrive between will- and didFinishLaunching, so the auto-launch
// decision is made here: a delivered disc wins over launching the game.
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    self.launched = YES;
    if (self.pendingURLs.count) {
        NSArray<NSURL *> *urls = [self.pendingURLs copy];
        self.pendingURLs = nil;
        [self showWindow];
        [self openDiscURLs:urls fromAppIcon:YES];
        return;
    }
    if (!self.documentDelivered && self.autoLaunch && ReadyDiscPath()) {
        [self play:nil];   // execs the game; on failure it shows the window with the error
        return;
    }
    [self showWindow];
}

- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls {
    self.documentDelivered = YES;
    if (!self.launched) {
        if (!self.pendingURLs) self.pendingURLs = [NSMutableArray array];
        [self.pendingURLs addObjectsFromArray:urls];
        return;
    }
    [self openDiscURLs:urls fromAppIcon:YES];
}

- (BOOL)canAcceptDiscDrop { return !self.busy && !self.window.attachedSheet; }

// A disc dropped on the window or the app icon: validate, then run setup (the same flow as the open panel).
// From the app icon, an existing valid setup is only replaced after confirmation.
- (void)openDiscURLs:(NSArray<NSURL *> *)urls fromAppIcon:(BOOL)fromAppIcon {
    if (![self canAcceptDiscDrop]) {   // setup running (or an alert/panel is open): ignore
        NSBeep();
        return;
    }
    if (fromAppIcon) [self showWindow];
    NSString *resolved = nil;
    if (urls.count != 1 || !urls[0].isFileURL ||
        ValidateDiscInput(urls[0].path, &resolved, NULL) == DiscInputInvalid) {
        [self showError:InvalidDiscError()];
        return;
    }
    if (!fromAppIcon || !ReadyDiscPath()) {
        [self runSetup:resolved];
        return;
    }
    NSAlert *alert = [NSAlert new];
    alert.messageText = @"Use this disc and run setup again?";
    alert.informativeText = [NSString stringWithFormat:@"Halo 3 is already set up. Setup will run again from:\n%@",
                                                       resolved];
    [alert addButtonWithTitle:@"Run Setup"];
    [alert addButtonWithTitle:@"Cancel"];
    [alert beginSheetModalForWindow:self.window
                  completionHandler:^(NSModalResponse response) {
                      if (response == NSAlertFirstButtonReturn && !self.busy) [self runSetup:resolved];
                  }];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return YES; }

- (BOOL)windowShouldClose:(NSWindow *)window { return !self.busy; }

- (BOOL)panel:(id)sender shouldEnableURL:(NSURL *)url {
    NSNumber *isDir = nil;
    [url getResourceValue:&isDir forKey:NSURLIsDirectoryKey error:nil];
    return isDir.boolValue || [url.pathExtension caseInsensitiveCompare:@"iso"] == NSOrderedSame;
}

- (void)chooseDisc:(id)sender {
    if (self.busy) return;
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.title = @"Select Halo 3 ISO or disc folder";
    panel.message = @"Select a Halo 3 .iso file, or a folder containing default.xex.";
    panel.prompt = @"Select";
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = YES;
    panel.allowsMultipleSelection = NO;
    panel.delegate = self;
    [panel beginSheetModalForWindow:self.window
                  completionHandler:^(NSModalResponse response) {
                      if (response != NSModalResponseOK || !panel.URL) return;
                      NSString *path = nil;
                      if (ValidateDiscInput(panel.URL.path, &path, NULL) == DiscInputInvalid) {
                          [self showError:InvalidDiscError()];
                          return;
                      }
                      [self runSetup:path];
                  }];
}

- (void)appendLog:(NSString *)line {
    NSDictionary *attrs = @{ NSFontAttributeName : self.log.font ?: [NSFont systemFontOfSize:10],
                             NSForegroundColorAttributeName : [NSColor textColor] };
    [self.log.textStorage appendAttributedString:[[NSAttributedString alloc]
                                                     initWithString:[line stringByAppendingString:@"\n"]
                                                         attributes:attrs]];
    if (self.log.textStorage.length > 200000)
        [self.log.textStorage deleteCharactersInRange:NSMakeRange(0, self.log.textStorage.length - 100000)];
    [self.log scrollToEndOfDocument:nil];
}

- (void)runSetup:(NSString *)path {
    self.busy = YES;
    self.status.stringValue = @"Preparing…";
    self.bar.doubleValue = 0;
    [self refreshButtons];
    [self appendLog:[NSString stringWithFormat:@"Source: %@", path]];
    ProgressBlock progress = ^(double fraction, NSString *message) {
        dispatch_async(dispatch_get_main_queue(), ^{
            if (fraction >= 0) {
                self.bar.doubleValue = fraction;
                self.status.stringValue = message;
            } else {
                [self appendLog:message];
            }
        });
    };
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSError *error = nil;
        NSString *disc = PerformSetup(path, progress, NO, &error);
        dispatch_async(dispatch_get_main_queue(), ^{
            self.busy = NO;
            if (!disc) {
                self.bar.doubleValue = 0;
                [self refreshButtons];
                [self showError:error];
                return;
            }
            self.bar.doubleValue = 1;
            [self appendLog:@"Setup complete."];
            [self refreshButtons];
            [self play:nil];
        });
    });
}

- (void)showError:(NSError *)error {
    [self appendLog:[NSString stringWithFormat:@"Error: %@", error.localizedDescription]];
    NSAlert *alert = [NSAlert new];
    alert.alertStyle = NSAlertStyleCritical;
    alert.messageText = error.localizedDescription;
    NSString *detail = error.localizedRecoverySuggestion ?: @"";
    alert.informativeText = [NSString stringWithFormat:@"%@\n\nLog: %@", detail, DataPath(@"setup.log")];
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
}

- (void)play:(id)sender {
    NSString *disc = ReadyDiscPath();
    if (!disc) return;
    [self.window orderOut:nil];
    RefreshMslArchive();
    NSString *failure = ExecGame(PrepareLaunch(disc, self.gameArgs));
    [self.window makeKeyAndOrderFront:nil];
    [self showError:SetupError(@"Could Not Start Halo 3", failure)];
}

@end

// ---------------------------------------------------------------------------------------------

static int Usage(void) {
    fprintf(stderr, "usage: Halo3Launcher [game args...]\n"
                    "       Halo3Launcher --setup-only <iso-or-disc-dir> [--data <dir>]\n"
                    "       Halo3Launcher --print-launch [--data <dir>] [game args...]\n"
                    "       Halo3Launcher --validate-disc <iso-or-disc-dir>\n");
    return 2;
}

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSArray<NSString *> *all = [NSProcessInfo processInfo].arguments;
        NSString *setupInput = nil, *validateInput = nil;
        BOOL setupOnly = NO, printLaunch = NO;
        NSMutableArray<NSString *> *gameArgs = [NSMutableArray array];
        g_dataDir = DefaultDataDir();
        for (NSUInteger i = 1; i < all.count; ++i) {
            NSString *arg = all[i];
            if ([arg isEqualToString:@"--setup-only"]) {
                if (++i >= all.count) return Usage();
                setupOnly = YES;
                setupInput = all[i];
            } else if ([arg isEqualToString:@"--data"]) {
                if (++i >= all.count) return Usage();
                g_dataDir = [all[i] stringByStandardizingPath];
                g_dataOverride = YES;
            } else if ([arg isEqualToString:@"--print-launch"]) {
                printLaunch = YES;
            } else if ([arg isEqualToString:@"--validate-disc"]) {
                if (++i >= all.count) return Usage();
                validateInput = all[i];
            } else {
                [gameArgs addObject:arg];
            }
        }

        if (validateInput) {   // test hook for the drop / app-icon validation (no setup, no launch)
            NSString *resolved = nil, *reason = nil;
            DiscInputKind kind = ValidateDiscInput(validateInput, &resolved, &reason);
            if (kind == DiscInputInvalid) {
                printf("invalid %s\n", reason.UTF8String);
                return 1;
            }
            printf("%s %s\n", kind == DiscInputIso ? "iso" : "folder", resolved.fileSystemRepresentation);
            return 0;
        }

        if (setupOnly) {
            NSError *error = nil;
            NSString *disc = PerformSetup(setupInput, nil, YES, &error);
            if (!disc) {
                fprintf(stderr, "Halo3Launcher: %s\n%s\n", error.localizedDescription.UTF8String,
                        error.localizedRecoverySuggestion.UTF8String ?: "");
                return 1;
            }
            printf("Halo3Launcher: setup complete (disc %s, data %s)\n", disc.UTF8String, g_dataDir.UTF8String);
            return 0;
        }

        BOOL forceSetup = ([NSEvent modifierFlags] & NSEventModifierFlagOption) != 0;
        NSString *disc = forceSetup ? nil : ReadyDiscPath();
        if (printLaunch) {
            if (!disc) {
                fprintf(stderr, "Halo3Launcher: setup required (no valid %s)\n", DataPath(@"setup.ready").UTF8String);
                return 1;
            }
            NSArray<NSString *> *cmd = PrepareLaunch(disc, gameArgs);
            const char *keys[] = { "HALO3_DISC", "HALO3_DATA", "HALO3_RENDERER", "HALO3_RENDERER_FALLBACK",
                                   "HALO3_METAL_MSL_ARCHIVE" };
            for (size_t k = 0; k < sizeof(keys) / sizeof(keys[0]); ++k)
                printf("%s=%s\n", keys[k], getenv(keys[k]) ?: "(unset)");
            printf("exec %s\n", [cmd componentsJoinedByString:@" "].UTF8String);
            return 0;
        }
        // The game is launched from applicationDidFinishLaunching (not here) so a disc dropped on the app icon,
        // delivered by application:openURLs: during launch, is handled instead of auto-launching the game.
        // Launcher/game arguments (e.g. --data <dir>) are not documents to open.
        [[NSUserDefaults standardUserDefaults] registerDefaults:@{ @"NSTreatUnknownArgumentsAsOpen" : @"NO" }];
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        LauncherDelegate *delegate = [LauncherDelegate new];
        delegate.gameArgs = gameArgs;
        delegate.autoLaunch = disc != nil;
        NSApp.delegate = delegate;
        [NSApp run];
        (void)argc;
        (void)argv;
    }
    return 0;
}
