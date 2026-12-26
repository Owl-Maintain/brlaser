// Scans one A4 flatbed page with ImageCaptureCore (first available scanner).
// Usage: scan-page <output-file> [dpi]
// Build: clang -fobjc-arc -framework Foundation -framework ImageCaptureCore tools/scan-page.m -o build/scan-page
#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ImageCaptureCore.h>

@interface ScannerRunner : NSObject <ICDeviceBrowserDelegate, ICScannerDeviceDelegate>
@property (strong) ICDeviceBrowser *browser;
@property (strong) ICScannerDevice *scanner;
@property (copy) NSString *outputPath;
@property (assign) NSUInteger dpi;
@property (strong) NSURL *scannedURL;
@property (copy) NSString *token;
@property (strong) NSDate *scanStart;
@property (assign) BOOL sessionOpened;
@property (assign) BOOL scanRequested;
@property (assign) int selectAttempts;
@end

@implementation ScannerRunner

- (instancetype)initWithOutput:(NSString *)path dpi:(NSUInteger)dpi {
  if ((self = [super init])) {
    _outputPath = [path copy];
    _dpi = dpi;
  }
  return self;
}

- (void)start {
  self.browser = [[ICDeviceBrowser alloc] init];
  self.browser.delegate = self;
  self.browser.browsedDeviceTypeMask = (ICDeviceTypeMask)(ICDeviceTypeMaskScanner |
      ICDeviceLocationTypeMaskLocal | ICDeviceLocationTypeMaskBonjour);
  [self.browser start];
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didAddDevice:(ICDevice *)device moreComing:(BOOL)moreComing {
  if (![device isKindOfClass:[ICScannerDevice class]] || self.scanner) {
    return;
  }
  ICScannerDevice *s = (ICScannerDevice *)device;
  fprintf(stderr, "found scanner: %s (%s)\n", [[s name] UTF8String], [[s UUIDString] UTF8String]);
  self.scanner = s;
  s.delegate = self;
  [s requestOpenSession];
}

- (void)attemptSelect {
  if (self.scanRequested) {
    return;
  }
  self.selectAttempts++;
  [self.scanner requestSelectFunctionalUnit:ICScannerFunctionalUnitTypeFlatbed];
}

- (void)device:(ICDevice *)device didOpenSessionWithError:(NSError *)error {
  if (error) {
    fprintf(stderr, "open session failed: %s\n", [[error localizedDescription] UTF8String]);
    exit(2);
  }
  if (!self.sessionOpened) {
    self.sessionOpened = YES;
    // The network scanner populates its functional units shortly after the
    // session opens; retry selection until it is ready.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.5 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ [self attemptSelect]; });
  }
}

- (void)scannerDevice:(ICScannerDevice *)scanner didSelectFunctionalUnit:(ICScannerFunctionalUnit *)unit error:(NSError *)error {
  if (error) {
    if (error.code == -9922 && self.selectAttempts < 12) {
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.5 * NSEC_PER_SEC)),
                     dispatch_get_main_queue(), ^{ [self attemptSelect]; });
      return;
    }
    fprintf(stderr, "select functional unit failed: %s\n", [[error localizedDescription] UTF8String]);
    exit(3);
  }
  if (self.scanRequested) {
    return;
  }
  self.scanRequested = YES;
  NSUInteger res = self.dpi;
  NSIndexSet *supported = unit.supportedResolutions;
  if (![supported containsIndex:res]) {
    __block NSUInteger best = [supported lastIndex];
    __block BOOL found = NO;
    [supported enumerateIndexesUsingBlock:^(NSUInteger i, BOOL *stop) {
      if (i >= res) { best = i; found = YES; *stop = YES; }
    }];
    if (!found) { best = [supported lastIndex]; }
    fprintf(stderr, "requested dpi %lu not supported; using %lu (supported: %s)\n",
            (unsigned long)res, (unsigned long)best, [[supported description] UTF8String]);
    res = best;
  }
  unit.resolution = res;
  unit.pixelDataType = ICScannerPixelDataTypeGray;
  unit.bitDepth = ICScannerBitDepth8Bits;
  if ([unit isKindOfClass:[ICScannerFunctionalUnitFlatbed class]]) {
    ICScannerFunctionalUnitFlatbed *fb = (ICScannerFunctionalUnitFlatbed *)unit;
    if ([fb.supportedDocumentTypes containsIndex:ICScannerDocumentTypeA4]) {
      fb.documentType = ICScannerDocumentTypeA4;
    }
  }
  if (unit.measurementUnit == ICScannerMeasurementUnitInches) {
    unit.scanArea = NSMakeRect(0, 0, 210.0 / 25.4, 297.0 / 25.4);
  } else if (unit.measurementUnit == ICScannerMeasurementUnitCentimeters) {
    unit.scanArea = NSMakeRect(0, 0, 21.0, 29.7);
  } else {
    unit.scanArea = NSMakeRect(0, 0, 210.0, 297.0);
  }
  fprintf(stderr, "unit=%lu res=%lu scanArea=%.2fx%.2f unit=%lu\n",
          (unsigned long)unit.type, (unsigned long)unit.resolution,
          unit.scanArea.size.width, unit.scanArea.size.height,
          (unsigned long)unit.measurementUnit);
  scanner.transferMode = ICScannerTransferModeFileBased;
  NSString *dir = [self.outputPath stringByDeletingLastPathComponent];
  scanner.downloadsDirectory = [NSURL fileURLWithPath:(dir.length ? dir : @".")];
  self.token = [NSString stringWithFormat:@"scan-%d-%ld", getpid(), (long)time(NULL)];
  scanner.documentName = self.token;
  scanner.documentUTI = @"public.png";
  self.scanStart = [NSDate date];
  fprintf(stderr, "requesting scan -> %s (token %s)\n", [self.outputPath UTF8String], [self.token UTF8String]);
  [scanner requestScan];
}

- (void)scannerDevice:(ICScannerDevice *)scanner didScanToURL:(NSURL *)url {
  fprintf(stderr, "received scan: %s\n", [[url path] UTF8String]);
  self.scannedURL = url;
}

- (void)scannerDevice:(ICScannerDevice *)scanner didCompleteScanWithError:(NSError *)error {
  if (error) {
    fprintf(stderr, "scan failed: %s\n", [[error localizedDescription] UTF8String]);
    exit(4);
  }
  NSFileManager *fm = [NSFileManager defaultManager];
  NSString *dir = [self.outputPath stringByDeletingLastPathComponent];
  if (dir.length == 0) {
    dir = @".";
  }
  NSURL *out = [NSURL fileURLWithPath:self.outputPath];
  NSURL *found = nil;
  for (int i = 0; i < 60 && !found; i++) {
    if (self.scannedURL && [fm fileExistsAtPath:[self.scannedURL path]]) {
      found = self.scannedURL;
      break;
    }
    NSArray<NSString *> *names = [fm contentsOfDirectoryAtPath:dir error:nil];
    for (NSString *name in names) {
      if (![name hasPrefix:@"scan-"] || ![name hasSuffix:@".png"]) {
        continue;
      }
      NSString *full = [dir stringByAppendingPathComponent:name];
      NSDictionary *attrs = [fm attributesOfItemAtPath:full error:nil];
      NSDate *mtime = [attrs objectForKey:NSFileModificationDate];
      if ([attrs fileSize] > 0 && [mtime compare:[self.scanStart dateByAddingTimeInterval:-2.0]] != NSOrderedAscending) {
        found = [NSURL fileURLWithPath:full];
        break;
      }
    }
    if (!found) {
      usleep(200000);
    }
  }
  if (!found) {
    fprintf(stderr, "scan produced no file for token %s in %s\n", [self.token UTF8String], [dir UTF8String]);
    exit(7);
  }
  if (![[found path] isEqualToString:self.outputPath]) {
    if ([fm fileExistsAtPath:self.outputPath]) {
      [fm removeItemAtURL:out error:nil];
    }
    NSError *moveErr = nil;
    if (![fm moveItemAtURL:found toURL:out error:&moveErr]) {
      fprintf(stderr, "could not move scan to %s: %s\n", [self.outputPath UTF8String],
              [[moveErr localizedDescription] UTF8String]);
      exit(6);
    }
  }
  fprintf(stderr, "scan complete: %s\n", [self.outputPath UTF8String]);
  [scanner requestCloseSession];
  exit(0);
}

- (void)device:(ICDevice *)device didCloseSessionWithError:(NSError *)error {
  (void)error;
}

@end

int main(int argc, char *argv[]) {
  @autoreleasepool {
    if (argc < 2) {
      fprintf(stderr, "usage: scan-page <output.png> [dpi]\n");
      return 2;
    }
    NSString *out = [NSString stringWithUTF8String:argv[1]];
    NSUInteger dpi = argc > 2 ? (NSUInteger)atoi(argv[2]) : 600;
    ScannerRunner *runner = [[ScannerRunner alloc] initWithOutput:out dpi:dpi];
    [runner start];
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:240];
    while ([deadline timeIntervalSinceNow] > 0) {
      [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.25]];
    }
    fprintf(stderr, "timeout waiting for scanner\n");
    return 5;
  }
}
