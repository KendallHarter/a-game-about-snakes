# Each note (the parts we care about) looks like this
# <note>
#    <pitch>
#       <step>{Note Name}</step>
#       <alter>{+1/-1 if sharp/flat}</alter>
#       <octave>{Octave number}</octave>
#    </pitch>
#    <duration>{note duration; quarter note=4}</duration>
# </note>
# A rest note looks very similar but has a <rest/> tag and no pitch (obviously)
# Note that the alter is present even if the flat/sharp is part of the key
# There is also a <chord/> tag if it is a chord with the previous note

# For tempo stuff:
# The element is part of the measure, and it is in a direction tag
# The part we care about looks like:
# <direction placement="above">
#    <sound tempo="180"/>
# </direction>

# Finally, for the repeat bars so we know where to loop the music:
# The left one looks like:
# <barline location="left">
#    <repeat direction="forward"/>
# </barline>
# The right one looks like:
# <barline location="right">
#    <repeat direction="backward"/>
# </barline>

import xml.dom.minidom
import sys
from typing import Optional
from functools import reduce
import operator
import itertools
import os

MAX_SIMULTANEOUS_NOTES = 4
# The shortest possible note; used for calculating the length of notes when
# writing out the C++ values
BASE_NOTE_DURATION = 1 / 128

# Offset size for each octave
OCTAVE_OFFSET = 12
# Offsets for MIDI notes
MIDI_OFFSETS = {
   'C': 0,
   'D': 2,
   'E': 4,
   'F': 5,
   'G': 7,
   'A': 9,
   'B': 11
}

# Note from XML, used before voices are allocated/during allocation
class note:
   def __init__(self, info: xml.dom.minidom.Element):
      if pitches := info.getElementsByTagName("pitch"):
         assert len(pitches) == 1
         pitch = pitches[0]
         self.step = pitch.getElementsByTagName("step")[0].firstChild.nodeValue
         self.octave = int(pitch.getElementsByTagName("octave")[0].firstChild.nodeValue)
         if alters := pitch.getElementsByTagName("alter"):
            self.alter = int(alters[0].firstChild.nodeValue)
         else:
            self.alter = 0
         self.is_rest = False
      else:
         # TODO: Verify if this is always true (probably isn't for percussion)
         #       Is there even going to be percussion though?
         self.is_rest = True
      self.duration = int(info.getElementsByTagName("duration")[0].firstChild.nodeValue)
      assert self.duration >= 1


def note_to_index(note_: note) -> int:
   if note_.is_rest:
      return 255
   # Index zero for MIDI is -1 octave of C so add one to the given octave
   return (note_.octave + 1) * OCTAVE_OFFSET + MIDI_OFFSETS[note_.step]


# Note used once voices are allocated
class voiced_note:
   def __init__(self, is_rest: bool, index: int, duration: int, start_beat: int, tempo: float, measure_no: int):
      self.is_rest = is_rest
      self.note_index = index
      self.duration = duration
      self.start_beat = start_beat
      self.tempo = tempo
      self.measure_no = measure_no
      self.write_len = 0


class staff:
   def __init__(self):
      self.notes: list[list[note]] = []
      self.max_simultaneous_notes = 0


class time_signature:
   def __init__(self, top: int, bottom: int):
      self.top = top
      self.bottom = bottom

   def __eq__(self, other):
      return self.top == other.top and self.bottom == other.bottom


class measure:
   def __init__(self):
      self.tempo_change: Optional[int] = None
      self.start_repeat = False
      self.end_repeat = False
      self.staffs: dict[int, staff] = {}
      self.time_signature_change: Optional[time_signature] = None


if len(sys.argv) != 4:
   sys.exit(f"Usage:\n{sys.argv[0]} musicxml_file metadata_file output_file")

musicxml_file = sys.argv[1]
meta_data_file = sys.argv[2]
output_file = sys.argv[3]

data = xml.dom.minidom.parse(musicxml_file)

score = data.getElementsByTagName("score-partwise")[0]

parts: list[list[measure]] = []

for part in score.getElementsByTagName("part"):
   parts.append([])
   cur_part = parts[-1]
   for measure_ in part.getElementsByTagName("measure"):
      cur_part.append(measure())
      cur_measure = cur_part[-1]
      # Check for time signature
      if attrs := measure_.getElementsByTagName("attributes"):
         if time := attrs[0].getElementsByTagName("time"):
            beats = int(time[0].getElementsByTagName("beats")[0].firstChild.nodeValue)
            beat_type = int(time[0].getElementsByTagName("beat-type")[0].firstChild.nodeValue)
            cur_measure.time_signature_change = time_signature(beats, beat_type)
         if divs := attrs[0].getElementsByTagName("divisions"):
            divisions = int(divs[0].firstChild.nodeValue)
      # Check for tempo changes
      if directions := measure_.getElementsByTagName("direction"):
         for direction in directions:
            if sounds := measure_.getElementsByTagName("sound"):
               for sound in sounds:
                  cur_measure.tempo_change = int(sound.getAttribute("tempo"))
      # Add the notes
      for note_ in measure_.getElementsByTagName("note"):
         next_note = note(note_)
         staff_no = int(note_.getElementsByTagName("staff")[0].firstChild.nodeValue)
         if staff_no not in cur_measure.staffs:
            cur_measure.staffs[staff_no] = staff()
         cur_staff = cur_measure.staffs[staff_no]
         if _ := note_.getElementsByTagName("chord"):
            cur_staff.notes[-1].append(next_note)
         else:
            cur_staff.notes.append([note(note_)])
      # Check for repeats
      if barlines := measure_.getElementsByTagName("barline"):
         assert len(barlines) == 1
         repeats = barlines[0].getElementsByTagName("repeat")
         assert len(repeats) == 1
         direction = repeats[0].getAttribute("direction")
         if direction == "forward":
            cur_measure.start_repeat = True
         elif direction == "backward":
            cur_measure.end_repeat = True
            break
         else:
            sys.exit(f"Illegal repeat direction of {direction}")

# Prune staffs that are nothing but rests
for part in parts:
   is_all_rests_staffs = {}
   for measure_ in part:
      for staff_no, staff_data in measure_.staffs.items():
         if staff_no not in is_all_rests_staffs:
            is_all_rests_staffs[staff_no] = True
         # Only need to check for non-rests if we've only seen rests so far
         if is_all_rests_staffs[staff_no]:
            for notes in staff_data.notes:
               for note_ in notes:
                  if not note_.is_rest:
                     is_all_rests_staffs[staff_no] = False
   # Delete the staffs now
   for measure_ in part:
      for staff_no, delete_staff in is_all_rests_staffs.items():
         if delete_staff:
            del measure_.staffs[staff_no]

# Ensure some tempo is given at the start of the first measure
# Also grab the time signature and assume it's the same throughout the piece
for part in parts:
   tempo = None
   beats_per_measure = None
   cur_time_signature = None
   measure_ = part[0]
   if measure_.tempo_change:
      tempo = measure_.tempo_change
   if measure_.time_signature_change:
      cur_time_signature = measure_.time_signature_change
      beats_per_measure = int(4 * divisions * measure_.time_signature_change.top / measure_.time_signature_change.bottom)
   if tempo is None:
      sys.exit("No tempo given at first measure")
   if beats_per_measure is None:
      sys.exit("No time signature given at first measure")

# Assign voice numbers
# This is basically if each voice is used for each measure for each beat
voice_used = []
for _ in range(len(parts[0])):
   voice_used.append([])
   for _ in range(MAX_SIMULTANEOUS_NOTES):
      voice_used[-1].append([])
      voice_used[-1][-1] = [False] * beats_per_measure

voices: list[list[voiced_note]] = []
for i in range(MAX_SIMULTANEOUS_NOTES):
   voices.append([])

start_repeat_beat = 0
end_repeat_beat = len(parts[0]) * beats_per_measure
tempos = []
for part_no, part in enumerate(parts):
   cur_tempo = tempo
   for measure_no, measures in enumerate(part):
      if measures.tempo_change:
         cur_tempo = measures.tempo_change
      tempos.append(cur_tempo)
      # Assume the same time signature throughout the piece
      # TODO: Maybe remove this assumption later
      assert not measure_.time_signature_change or cur_time_signature == measure_.time_signature_change
      # Check if this is the start repeat
      if measures.start_repeat:
         start_repeat_beat = measure_no * beats_per_measure
      for staff_ in measures.staffs.values():
         cur_beat = 0
         for note_list in staff_.notes:
            for note_ in note_list:
               if note_.is_rest:
                  continue
               assigned = False
               for voice_no, voice in enumerate(voice_used[measure_no]):
                  # Check if there's enough room in the voice to put this voice
                  if not reduce(operator.and_, voice[cur_beat:cur_beat + note_.duration], True):
                     # There is; assign it the voice number and mark this as used
                     assigned = True
                     for i in range(cur_beat, cur_beat + note_.duration):
                        voice[i] = True
                     voices[voice_no].append(voiced_note(
                        note_.is_rest,
                        note_to_index(note_),
                        note_.duration,
                        measure_no * beats_per_measure + cur_beat,
                        cur_tempo,
                        measure_no)
                     )
                     break
               if not assigned:
                  sys.exit(f"Too many simultaneous voices in measure number {measure_no + 1}")
            cur_beat += note_list[0].duration

# Look at where notes haven't been allocated and add rests
# We don't add rests across measures yet
# (if a voice is nothing but rests don't do anything with it)
for voice_no, voice in enumerate(voices):
   if len(voice) == 0:
      continue
   for measure_no, tempo in enumerate(tempos):
      used_voice = voice_used[measure_no][voice_no]
      cur_beat = 0
      for is_used, iter_ in itertools.groupby(used_voice):
         length = sum(1 for _ in iter_)
         if not is_used:
            start_beat = measure_no * beats_per_measure + cur_beat
            voice.append(voiced_note(
               True,
               255,
               length,
               start_beat,
               tempo,
               measure_no
            ))
         cur_beat += length

for voice in voices:
   voice.sort(key=lambda x: x.start_beat)

# TODO: Compress rests together
# Need to consider tempo changes and start of loop as those can't be compressed together

# With our unit length being 1/128 of a second that means we do this math:
# Example with 120 tempo, meaning a quarter note lasts .5 seconds, or 64 1/128 seconds
# 120 quarters / min -> 2 quarters / sec -> .5 sec / quarter

quarters_per_measure = beats_per_measure // divisions
for voice in voices:
   # We do some extra math to ensure each measure lines up so the various tracks don't desync
   for measure_no, notes in itertools.groupby(voice, key=lambda x: x.measure_no):
      total_len_so_far = 0
      for note_ in notes:
         measure_len = round(quarters_per_measure * (1.0 / (note_.tempo / 60.0) / BASE_NOTE_DURATION))
         add_len = round(measure_len * (note_.duration / beats_per_measure))
         if add_len + total_len_so_far < measure_len:
            note_.write_len = add_len
            total_len_so_far += add_len
         else:
            assert measure_len - total_len_so_far > 0
            note_.write_len = int(measure_len - total_len_so_far)
            total_len_so_far += int(measure_len - total_len_so_far)
      # We may need to add extra duration if the truncation results in a shorter time
      if total_len_so_far != measure_len:
         assert measure_len > total_len_so_far
         note_.write_len += measure_len - total_len_so_far

# Now we can finally write the song data
realpath = os.path.realpath(musicxml_file)
base_name = os.path.splitext(os.path.basename(realpath))[0]
header_guard = base_name.upper()
with open(output_file, 'w') as f:
   f.write(
      f"#ifndef MUSIC_{header_guard}_HPP\n"
      f"#define MUSIC_{header_guard}_HPP\n"
      f'#include "common_classes.hpp"\n'
      f"namespace {base_name} {{\n"
   )
   for voice_no, voice in enumerate(voices):
      if len(voice) == 0:
         f.write(f"inline constexpr const track_data& track{voice_no} = null_track;\n")
      else:
         # Write the notes
         f.write(f"inline constexpr song_note notes_for_track{voice_no}[]{{\n")
         for note_ in voice:
            # TODO: The 0 here is the instrument index
            #       Eventually meta-data needs to be read and used for tracking which instrument to use
            f.write(f"{{{note_.note_index}, 0, {note_.write_len}}},\n")
         # Find the loop point for the track
         for note_no, note_ in enumerate(voice):
            if note_.start_beat == start_repeat_beat:
               loop_point = note_no
         f.write(
            f"}};\n"
            f"inline constexpr track_data track{voice_no}{{notes_for_track{voice_no}, {loop_point}}};\n\n"
         )

   f.write(
      f"inline constexpr song_data song{{&track0, &track1, &track2, &track3}};\n"
      f"}}\n"
      f"#endif\n"
   )
