// Encodes a PNG frame sequence + WAV into an H.264/AAC .mp4 using AVFoundation (no ffmpeg needed).
// usage: encode_trailer <framesDir> <audio.wav> <out.mp4> [fps]
import AVFoundation
import CoreGraphics
import ImageIO
import Foundation

let args = CommandLine.arguments
guard args.count >= 4 else { print("usage: encode_trailer <framesDir> <audio.wav> <out.mp4> [fps]"); exit(1) }
let dir = URL(fileURLWithPath: args[1]), wavURL = URL(fileURLWithPath: args[2]), outURL = URL(fileURLWithPath: args[3])
let fps = Int32(args.count > 4 ? Int(args[4]) ?? 30 : 30)

let frames = (try FileManager.default.contentsOfDirectory(atPath: dir.path)).filter { $0.hasPrefix("f") && $0.hasSuffix(".png") }.sorted()
guard let firstSrc = CGImageSourceCreateWithURL(dir.appendingPathComponent(frames[0]) as CFURL, nil),
      let first = CGImageSourceCreateImageAtIndex(firstSrc, 0, nil) else { print("no frames"); exit(1) }
let W = first.width, H = first.height

try? FileManager.default.removeItem(at: outURL)
let writer = try AVAssetWriter(outputURL: outURL, fileType: .mp4)
let vIn = AVAssetWriterInput(mediaType: .video, outputSettings: [
  AVVideoCodecKey: AVVideoCodecType.h264, AVVideoWidthKey: W, AVVideoHeightKey: H,
  AVVideoCompressionPropertiesKey: [AVVideoAverageBitRateKey: 12_000_000, AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel, AVVideoMaxKeyFrameIntervalKey: 30]])
vIn.expectsMediaDataInRealTime = false
let adaptor = AVAssetWriterInputPixelBufferAdaptor(assetWriterInput: vIn, sourcePixelBufferAttributes: [
  kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32ARGB, kCVPixelBufferWidthKey as String: W, kCVPixelBufferHeightKey as String: H])
writer.add(vIn)

let asset = AVURLAsset(url: wavURL)
let aTrack = asset.tracks(withMediaType: .audio).first
var reader: AVAssetReader? = nil, aOut: AVAssetReaderTrackOutput? = nil, aIn: AVAssetWriterInput? = nil
if let t = aTrack {
  reader = try AVAssetReader(asset: asset)
  aOut = AVAssetReaderTrackOutput(track: t, outputSettings: [AVFormatIDKey: kAudioFormatLinearPCM, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false, AVLinearPCMIsBigEndianKey: false, AVLinearPCMIsNonInterleaved: false])
  reader!.add(aOut!)
  aIn = AVAssetWriterInput(mediaType: .audio, outputSettings: [AVFormatIDKey: kAudioFormatMPEG4AAC, AVSampleRateKey: 44100, AVNumberOfChannelsKey: 2, AVEncoderBitRateKey: 256_000])
  aIn!.expectsMediaDataInRealTime = false
  writer.add(aIn!)
}
writer.startWriting(); writer.startSession(atSourceTime: .zero); reader?.startReading()

let group = DispatchGroup()
var fi = 0
group.enter()
vIn.requestMediaDataWhenReady(on: DispatchQueue(label: "video")) {
  while vIn.isReadyForMoreMediaData {
    if fi >= frames.count { vIn.markAsFinished(); group.leave(); return }
    autoreleasepool {
      guard let src = CGImageSourceCreateWithURL(dir.appendingPathComponent(frames[fi]) as CFURL, nil),
            let img = CGImageSourceCreateImageAtIndex(src, 0, nil), let pool = adaptor.pixelBufferPool else { return }
      var pbo: CVPixelBuffer? = nil; CVPixelBufferPoolCreatePixelBuffer(nil, pool, &pbo)
      guard let pb = pbo else { return }
      CVPixelBufferLockBaseAddress(pb, [])
      let ctx = CGContext(data: CVPixelBufferGetBaseAddress(pb), width: W, height: H, bitsPerComponent: 8, bytesPerRow: CVPixelBufferGetBytesPerRow(pb),
                          space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.noneSkipFirst.rawValue)!
      ctx.draw(img, in: CGRect(x: 0, y: 0, width: W, height: H))
      CVPixelBufferUnlockBaseAddress(pb, [])
      adaptor.append(pb, withPresentationTime: CMTime(value: CMTimeValue(fi), timescale: fps))
    }
    fi += 1
    if fi % 300 == 0 { print("video \(fi)/\(frames.count)") }
  }
}
if let ai = aIn, let ao = aOut {
  group.enter()
  ai.requestMediaDataWhenReady(on: DispatchQueue(label: "audio")) {
    while ai.isReadyForMoreMediaData {
      if let sb = ao.copyNextSampleBuffer() { ai.append(sb) } else { ai.markAsFinished(); group.leave(); return }
    }
  }
}
group.wait()
let done = DispatchSemaphore(value: 0)
writer.finishWriting { done.signal() }
done.wait()
if writer.status == .completed { print("wrote \(outURL.path) (\(frames.count) frames, \(W)x\(H) @ \(fps) fps)") } else { print("failed: \(String(describing: writer.error))"); exit(1) }
