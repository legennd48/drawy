# Assisted Handwriting: Feature Plan

## Purpose

Add an optional **Assisted Handwriting** mode that turns pen strokes on the
canvas into editable text. A button in the tools panel turns the mode on or off.
With the mode off, drawing works as it does today.

The recognized text should use Drawy's existing text appearance, including its
bundled Fuzzy Bubbles font. This makes the result look handwritten, but it does
not reproduce an individual user's personal handwriting.

## Proposed user experience

1. The user clicks the **Assisted Handwriting** toggle in the tools panel.
2. The button visibly indicates that the mode is on and provides an accessible
   name/tooltip describing its state.
3. Pen strokes on the canvas are collected as handwriting rather than sent to
   the currently selected drawing tool.
4. Recognition provides a live or near-live text preview. When a word or phrase
   is complete, the user accepts it or corrects it before it becomes normal
   Drawy text.
5. The user can turn the mode off at any time. The existing drawing tools then
   receive strokes normally.

For the first version, turning the mode on explicitly means "these strokes are
text." When it is off, a loop can be drawn as a shape as usual. This avoids
pretending the app can always infer whether a circle means a shape, `O`, or `0`.
Within text, recognition may use neighboring characters and words as context,
but uncertain results must remain easy to review and correct.

## Design fit with the current code

- The tools panel is a mutually exclusive `QButtonGroup` managed by
  [`ToolBar`](../src/components/toolbar.hpp). Assisted Handwriting should be a
  separate checkable toggle, not another member of that group, so enabling it
  does not replace the user's selected tool.
- [`UIContext`](../src/context/uicontext.cpp) creates the tools and connects
  toolbar changes. It is the natural place to own or coordinate the toggle
  state and update the canvas/controller behavior.
- [`Canvas`](../src/canvas/canvas.cpp) already receives tablet and mouse input.
  [`Controller`](../src/controller/controller.cpp) currently forwards tablet
  pressure while the selected tool processes mouse events. Input routing must
  handle Qt tablet-to-mouse event synthesis carefully so one pen stroke is
  recognized once, not duplicated.
- [`TextItem`](../src/item/text.hpp) represents editable text and already uses
  the Fuzzy Bubbles font in [`text.cpp`](../src/item/text.cpp). A recognized
  result should become a regular `TextItem`, rather than a new raster-only item.
- Normal [`InsertItemCommand`](../src/command/insertitemcommand.cpp) commands
  provide undo/redo. [`Serializer`](../src/serializer/serializer.cpp) and
  [`Loader`](../src/serializer/loader.cpp) already save and restore text items.
  Reusing these paths should keep assisted text editable, undoable, and
  compatible with existing Drawy files.

## Recognition approach

Use an **offline, local handwriting recognizer** for the initial implementation
if a suitably accurate and maintainable engine can be selected. This avoids
sending private writing to a service and allows use without a network
connection.

Before choosing an engine, build a small proof of concept and compare candidate
engines/models for:

- Recognition quality on real stylus strokes, rather than only handwriting
  photographed as an image.
- Supported languages and character sets.
- Whether inference can run locally and incrementally with acceptable latency.
- Model and runtime size, CPU/memory needs, and packaging impact.
- License compatibility with Drawy's GPL-3.0-or-later distribution.
- Availability of model files and permission to redistribute them.

Keep recognition behind a narrow interface so model selection does not spread
through the canvas, controller, or text-item code. Do not select or bundle a
model until its license, provenance, runtime requirements, and redistribution
terms have been checked.

## Implementation stages

### 1. Confirm a viable recognizer

- Prototype stroke capture and recognition with representative handwriting
  samples from the target pen/tablet setup.
- Measure latency and recognition quality, including spaces, punctuation,
  digits, and common ambiguous characters such as `O`/`0`.
- Confirm the model's language coverage, offline behavior, license, and
  distribution requirements.
- If no suitable offline option is viable, stop and present the tradeoffs
  before considering a network service or a large dependency.

### 2. Add the mode toggle and safe input routing

- Add a clearly labeled/checkable **Assisted Handwriting** button beside the
  existing tools, outside the mutually exclusive tool group.
- Show its active state accessibly and consistently with the current theme.
- Route pen input to handwriting capture only while the mode is enabled.
- Ensure normal tool behavior is unchanged when disabled; prevent tablet and
  synthesized mouse events from recording the same stroke twice.
- Define what happens when the user turns the mode off mid-stroke or while a
  recognition preview is pending. Prefer preserving the preview and asking the
  user to accept/discard it over silently losing writing.

### 3. Capture, recognize, and commit text

- Capture ordered stroke points and available pressure/timing information in
  canvas/world coordinates.
- Send completed strokes to the selected recognizer without blocking the UI.
- Display a pending/recognized preview near the writing position and let the
  user accept, edit, retry, or discard uncertain output.
- Use pauses and spatial gaps as word-boundary hints; allow explicit correction
  where recognition does not infer a space correctly.
- Commit accepted output as ordinary `TextItem` content at the written
  location, styled with Drawy's existing text properties and font.
- Record each accepted word or phrase as a normal undoable command. Ensure
  committed text can be selected, edited with the Text tool, saved, and loaded.

### 4. Refine and package

- Test with multiple users, handwriting styles, writing speeds, and supported
  input devices.
- Tune preview timing, spacing, confidence handling, and correction flow from
  observed results.
- Include model files and any required runtime in the eventual Ubuntu package
  only after checking size, license, and offline behavior.
- Document supported languages, known limitations, model attribution, and
  whether network access is ever used.

## Initial scope and exclusions

**Included**

- An on/off tools-panel control.
- Pen handwriting recognition into editable Drawy text.
- Text appearance consistent with the existing Fuzzy Bubbles text tool.
- Correction and safe handling of uncertain results.
- Undo/redo and Drawy-file persistence through existing text-item paths.
- Local/offline inference as the preferred design.

**Not promised for the first version**

- Perfect recognition for every handwriting style or language.
- Automatic, reliable intent detection between arbitrary drawn shapes and
  characters in the same mode. The explicit toggle is the initial intent signal.
- Conversion of recognized text into the user's exact personal handwriting.
- Handwriting recognition from a static image or imported scan.

## Acceptance criteria

- The button clearly toggles the feature on and off without changing the
  selected drawing tool.
- With the feature off, existing pen/mouse drawing behavior is unchanged.
- With it on, a pen-written supported word can be previewed, corrected, and
  committed as selectable/editable text at the appropriate canvas location.
- A single physical stroke is never processed twice because of tablet/mouse
  event synthesis.
- Accepted text participates in undo/redo and survives save/reopen.
- Recognition does not freeze the UI, and failed/uncertain recognition is
  surfaced rather than silently discarded or represented as a confident result.
- Any bundled model/runtime has verified redistribution terms, and the feature
  does not transmit handwriting over the network without explicit user consent.

## Main risks and decisions to revisit

- **Recognizer selection:** model quality, supported languages, license, and
  packaging size may rule out the preferred offline approach.
- **Input device differences:** Qt tablet support and pressure/timing data vary
  across devices and drivers; mouse fallback may have lower accuracy.
- **Ambiguity:** pauses and gaps do not always indicate spaces, and some
  characters are visually indistinguishable from shapes without context.
- **Review interaction:** the amount of live preview versus explicit
  accept/correct steps should be validated with users before optimizing for
  fully automatic insertion.

## Recognizer research update

The user chose on-device recognition and asked to investigate both isolated
characters and connected words before settling the first implementation.

### Connected-word candidate: OnlineHTR

The best lightweight candidate found so far is the
[OnlineHTR model](https://huggingface.co/PellelNitram/xournalpp-htr-online-htr).
It is a 3.8 MB ONNX model with an MIT model-card license. It recognizes ordered
pen strokes directly (no rasterization); its expected input is a grouped word or
line, so Drawy still needs to decide when strokes belong to one word. Its
published processing uses normalized stroke deltas and CTC decoding.

The model-card benchmark reports 45.8% exact word recall with a word-list beam
decoder, compared with 38.4% greedy exact recall, on 406 words from seven
Xournal++ documents and writers. The model was trained on IAM-OnDB rather than
Drawy users' writing, and the benchmark notes poor punctuation and
out-of-vocabulary performance. These results justify a local proof of concept
with review/correction, not silent automatic acceptance. The model card also
notes that IAM-OnDB has separate terms of use; those terms must be checked
before redistributing the weights.

### Isolated-character candidate: LipiTk

[LipiTk](https://lipitk.sourceforge.net/) provides small, local, C++ recognizers
for isolated English uppercase/lowercase characters, digits, and punctuation.
Its documentation reports 90.59–95.83% character accuracy and describes the
toolkit components as MIT-licensed unless otherwise noted. It does not solve
connected-word recognition, and its Linux release dates from 2012. Its build
and compatibility with current Ubuntu have not yet been verified.

### Larger image-based option

Microsoft's
[TrOCR base handwritten model](https://huggingface.co/microsoft/trocr-base-handwritten)
is an image-to-text line recognizer with a listed MIT license, but its model
weights are about 1.33 GB. It would require rendering strokes to an image and
would substantially increase download/package size, so it is not the preferred
first prototype.

### Prototype direction

Continue with a local, stroke-based proof of concept using OnlineHTR while
keeping LipiTk as a possible fallback for character-by-character input. Do not
add automatic transcription to normal canvas input until stroke grouping,
recognition quality on representative handwriting, model/data terms, and
undo/correction behavior are validated. Recognized text should still be
committed as a normal Drawy `TextItem` using the existing Fuzzy Bubbles font.

### Prototype implementation status

The first end-to-end prototype now includes:

- A separate **Assisted Handwriting** toolbar toggle; it does not change the
  selected drawing tool.
- Visible, temporary ink while a stroke is being captured and while a result
  is waiting for review. Uncommitted ink is retained until accepted or
  explicitly discarded.
- Local pointer-stroke capture while the toggle is on. A 900 ms pause groups
  the collected strokes into one recognition request; subsequent batches wait
  in a queue while the current result is reviewed.
- ONNX Runtime inference with the bundled 3.8 MB OnlineHTR model, running in a
  background task. A non-modal inline editor offers accept, retry, and discard.
  Accepted text is inserted as a normal text item, so it uses the existing
  font, selection, undo, and save/load behavior.
- Assisted-mode property controls for text color and font size, independent of
  the selected drawing tool.
- A smoke test that exercises empty-input validation and a real local model
  inference, plus a review-widget test for editing and its available actions.

This remains a proof of concept, not a release-ready recognizer. The
pause-based grouping can mistake multiple words for one line or split a word if
the writer pauses. The model is not validated against Drawy users' handwriting,
and its reported exact-word recall is low enough that correction is essential.
The next recognition milestone is to gather an opt-in, locally stored set of
representative writing samples and compare candidate models using character
and word error rates before selecting or tuning a recognizer. The model card
declares the weights MIT-licensed, but the IAM-OnDB dataset terms still need
review before redistributing a production package. Ubuntu builds now require
the ONNX Runtime development package; the Flatpak manifest still needs a
bundled runtime module before it can build this prototype.
