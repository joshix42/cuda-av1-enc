#!/usr/bin/env bash
# Encode any video FFmpeg can read with cuav1enc, and copy its audio and subtitles.
#   ./ffcuav1.sh INPUT OUTPUT.mkv [cuav1enc options]      e.g.  ./ffcuav1.sh in.mp4 out.mkv -q 130 --preset medium
# 10-bit video, colours and HDR10 data are taken over from the input (needs ffprobe next to ffmpeg).
#   DEPTH=8 or DEPTH=10 in front chooses the bits handed to the encoder; VF=scale=1280:-2 (any FFmpeg video filter) filters first
set -f -o pipefail
fail(){ echo "$*" >&2; exit 1; }
[ $# -ge 2 ] || fail "usage: ffcuav1.sh INPUT OUTPUT.mkv [cuav1enc options]"
dir=$(dirname "$(readlink -f "$0")") in=$1 out=$2; shift 2
# a path in front keeps FFmpeg from reading names such as -a.mkv or a:b.mkv as options or protocols
case $in in /*) ;; *) in=./$in;; esac
case $out in /*) ;; *) out=./$out;; esac
[ -f "$in" ] || fail "input not found"
[ "$in" -ef "$out" ] && fail "input and output are the same file"
[ -x "$dir/cuav1enc" ] && [ -x "$dir/ffargs" ] || fail "cuav1enc or ffargs not found next to this script: run ./build.sh first"
ff=${FFMPEG:-ffmpeg}; command -v "$ff" >/dev/null || fail "ffmpeg not found: install it, or set FFMPEG to its full path"
case $ff in */*) fp=${ff%/*}/ffprobe;; *) fp=ffprobe;; esac

# ffargs prints: pixel format, subtitle codec, frame rate (or -), then options for colours and HDR10 data
probe(){ "$fp" -v error "$@" -of flat "$in" 2>/dev/null; }
info=
if command -v "$fp" >/dev/null; then
    info=$({ probe -select_streams v:0 -read_intervals "%+#1" -show_streams -show_frames
        probe -select_streams s -show_entries stream=codec_name
        probe -select_streams v:0 -read_intervals "%+#1000" -show_entries packet=pts_time; } | "$dir/ffargs" | tr -d '"\r')
    [ -n "$(probe -select_streams v:0 -show_entries stream=codec_name)" ] || info=
fi
if [ -n "$info" ]; then read -r pix sub fps auto <<<"$info"
else echo "note: ffprobe could not read the input, so it is encoded as 8-bit without colour or HDR data" >&2; pix=yuv420p sub=copy fps=- auto=; fi
case ${DEPTH:-} in 8) pix=yuv420p;; 10) pix=yuv420p10le;; esac
case ${out,,} in *.mkv) ;; *) sub=copy;; esac
filter=(); [ -z "${VF:-}" ] || filter+=(-vf "$VF")
[ "$fps" = - ] || { filter+=(-r "$fps"); echo "note: uneven frame timing, encoding at $fps frames per second" >&2; }

# $auto is split into words on purpose; options given by the user come later and win
"$ff" -nostdin -v error -i "$in" -map 0:v:0 "${filter[@]}" -pix_fmt "$pix" -strict -1 -f yuv4mpegpipe - |
    "$dir/cuav1enc" -i - -o - --progress $auto "$@" |
    "$ff" -v error -y -f ivf -i - -i "$in" -map 0:v -map 1:a? -map 1:s? -map_metadata 1 -c copy -c:s "$sub" "$out"
