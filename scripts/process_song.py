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

MAX_SIMULTANEOUS_NOTES = 4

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

import xml.dom.minidom
import sys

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

class measure:
   def __init__(self):
      self.tempo_change = None
      self.start_repeat = False
      self.end_repeat = False
      self.staffs: dict[int, list[list[note]]] = {}


def note_to_index(note_: note) -> int:
   # Index zero for MIDI is -1 octave of C so add one to the given octave
   return (note_.octave + 1) * OCTAVE_OFFSET + MIDI_OFFSETS[note_.step]

if len(sys.argv) != 3:
   sys.exit(f"Usage:\n{sys.argv[0]} musicxml_file metadata_file")

musicxml_file = sys.argv[1]
meta_data_file = sys.argv[2]

data = xml.dom.minidom.parse(musicxml_file)

score = data.getElementsByTagName("score-partwise")[0]

parts: list[list[measure]] = []

for part in score.getElementsByTagName("part"):
   parts.append([])
   cur_part = parts[-1]
   for measure_ in part.getElementsByTagName("measure"):
      cur_part.append(measure())
      cur_measure = cur_part[-1]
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
            cur_measure.staffs[staff_no] = []
         cur_staff = cur_measure.staffs[staff_no]
         if _ := note_.getElementsByTagName("chord"):
            cur_staff[-1].append(next_note)
         else:
            cur_staff.append([note(note_)])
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
            for notes in staff_data:
               for note_ in notes:
                  if not note_.is_rest:
                     is_all_rests_staffs[staff_no] = False
   # Delete the staffs now
   for measure_ in part:
      for staff_no, delete_staff in is_all_rests_staffs.items():
         if delete_staff:
            del measure_.staffs[staff_no]

for part in parts:
   indexes = []
   for measures in part:
      staff = measures.staffs[1]
      for notes in staff:
         indexes.append(note_to_index(notes[0]))
   print(indexes)
   print(len(indexes))
