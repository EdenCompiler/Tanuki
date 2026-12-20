# Inkvoice — RPG-style NPC dialogue

Every spoken NPC line now types into the existing illustrated dialogue card.
Letters appear at a comfortable reading speed, with brief pauses after commas,
colons, semicolons and sentence endings. The final paragraph is wrapped before
revealing it, so words do not leap to a different line while being drawn.

- Default **Normal**: 32 characters per second, plus punctuation pauses.
- **Slow**: 18 characters per second.
- **Fast**: 60 characters per second.
- **Instant**: display the whole line.

Change this under **Settings → Dialogue speed**. The choice is saved with the
other preferences. Existing settings files default to Normal.

Press ENTER, SPACE, or click the dialogue card to reveal the remainder of the
current line immediately. A second press advances to the next line. While a
line is already finished, a single press advances as usual. The button reads
Reveal, Next, or Done depending on the conversation state. ESC keeps the
existing conversation exit behavior.

This applies to story-related NPC speech, generated resident greetings, and
Kindred's friendship/favor/faction responses. Menus and selectable choices
remain immediate and responsive. The adventure clock stays frozen while
talking; only presentation time is used. Opening the dialogue, revealing
letters or skipping the rest of a line never independently applies quest
effects, grants a reward, or repeats a choice.

Implementation: `tanuki/dialogue.lisp` contains the immutable timing logic and
stable word wrap. `game.lisp` and `relationships.lisp` reset the timing for
each new line. `ui.lisp` shows the visible prefix and `ui-actions.lisp`
handles pointer input. The settings codec persists the selected speed.
The new `tests/dialogue-tests.lisp` exercises real input, progress at different
speeds, punctuation, stable wrapping, instant mode, and social responses.
The native capture tool `bin/inkvoice-capture.lisp` demonstrates natural
typing, revealing a line, and advancing it through real gameplay inputs.
