/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/NativeClipboard.h"

#include "deskflow/Clipboard.h"
#include "platform/OSXClipboard.h"
#include "platform/OSXClipboardBMPConverter.h"
#include <QScopeGuard>

#import <AppKit/AppKit.h>

namespace deskflow::clipboard {

uint64_t revision()
{
  @autoreleasepool {
    return NSPasteboard.generalPasteboard.changeCount;
  }
}

std::string nativePng()
{
  @autoreleasepool {
    NSPasteboard *board = NSPasteboard.generalPasteboard;
    if (![board.types containsObject:NSPasteboardTypePNG] || [board.types containsObject:NSPasteboardTypeFileURL] ||
        [board.types containsObject:NSPasteboardTypeString] || [board.types containsObject:NSPasteboardTypeHTML])
      return {};
    NSData *data = [board dataForType:NSPasteboardTypePNG];
    if (data.length)
      return std::string(static_cast<const char *>(data.bytes), data.length);
    return {};
  }
}

bool readNative(Clipboard &contents, QStringList &files)
{
  @autoreleasepool {
    NSPasteboard *board = NSPasteboard.generalPasteboard;
    if ([board.types containsObject:NSPasteboardTypeFileURL]) {
      for (NSPasteboardItem *item in board.pasteboardItems) {
        NSString *value = [item stringForType:NSPasteboardTypeFileURL];
        NSURL *url = value ? [NSURL URLWithString:value] : nil;
        if (!url.isFileURL || !url.path.length || files.size() >= 128)
          return false;
        files.append(QString::fromNSString(url.path));
      }
      return !files.isEmpty();
    }
    OSXClipboard source;
    return Clipboard::copy(&contents, &source);
  }
}

bool publishNative(const Clipboard &contents, const QStringList &files, const std::string &png, uint64_t expected)
{
  @autoreleasepool {
    if (revision() != expected)
      return false;
    if (files.isEmpty()) {
      if (png.empty()) {
        OSXClipboard target;
        return Clipboard::copy(&target, &contents);
      }
      // Publish every representation in one write. Adding PNG after a
      // Carbon pasteboard write loses ownership on recent macOS versions.
      if (!contents.open(0))
        return false;
      const auto close = qScopeGuard([&] { contents.close(); });
      NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
#if !__has_feature(objc_arc)
      [item autorelease];
#endif
      auto add = [&](NSPasteboardType type, const std::string &data) {
        return [item setData:[NSData dataWithBytes:data.data() length:data.size()] forType:type];
      };
      using Format = IClipboard::Format;
      if (!add(NSPasteboardTypePNG, png) ||
          !add(@"com.microsoft.bmp", OSXClipboardBMPConverter().fromIClipboard(contents.get(Format::Bitmap))) ||
          (contents.has(Format::Text) && !add(NSPasteboardTypeString, contents.get(Format::Text))) ||
          (contents.has(Format::HTML) && !add(NSPasteboardTypeHTML, contents.get(Format::HTML))) ||
          revision() != expected)
        return false;
      NSPasteboard *board = NSPasteboard.generalPasteboard;
      [board clearContents];
      return [board writeObjects:@[item]];
    }
    NSMutableArray *urls = [NSMutableArray array];
    for (const auto &path : files)
      [urls addObject:[NSURL fileURLWithPath:path.toNSString()]];
    NSPasteboard *board = NSPasteboard.generalPasteboard;
    [board clearContents];
    return [board writeObjects:urls];
  }
}

} // namespace deskflow::clipboard
