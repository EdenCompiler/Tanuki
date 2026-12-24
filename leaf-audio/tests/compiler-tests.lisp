(defpackage :leaf-audio-tests (:use :cl :leaf :leaf-audio) (:export #:run))
(in-package :leaf-audio-tests)
(defun run () (run-tests :leaf-audio-tests))

(defun sample-score ()
  '(score :title "Test" :sample-rate 24000 :bpm 120 :tail .3 :seed 22
    (tempo 4 60)
    (phrase :cell (note 0 :c4 1 .7) (chord 1 (:d4 :minor7) 1 .6 :strum .03 :articulation :staccato))
    (bus :room :reverb .14 :room .61 :delay (.12 .2 .1) :compressor (-18 2 .02 .1))
    (track :piano :instrument :felt-piano :bus :room :pan -.5 :humanize-ms 3
      (clip :cell :at 0 :length 2 :repeat 2)
      (clip :cell :at 4 :length 2 :transpose 2 :stretch .5)
      (automate :pan (0 -.3) (4 .7)) (automate :expression (0 .5) (5 1.0)))
    (track :violin :instrument :solo-violin :pan .6
      (note 3 :a4 2 .8 :articulation :legato))))

(deftest harmonic-compiler-pitch-chords-and-tempo
  (check= 60 (pitch-midi :c4)) (check= 70 (pitch-midi :bb4)) (check= 61 (pitch-midi :c#4))
  (check= '(62 65 69 72 76) (chord-pitches '(:d4 :minor9)))
  (let ((s (compile-score (sample-score))))
    (check= 2d0 (beat-seconds 4 (score-plan-tempos s)))
    (check= 3d0 (beat-seconds 5 (score-plan-tempos s)))
    (check= 15 (length (track-plan-notes (first (score-plan-tracks s)))))
    (let ((n (find 62 (track-plan-notes (first (score-plan-tracks s))) :key #'compiled-note-pitch :test #'=)))
      (check n))
    (check= 2 (length (score-plan-tracks s)))))

(deftest phrase-expansion-and-humanization-are-deterministic
  (let* ((a (compile-score (sample-score))) (b (compile-score (sample-score)))
         (na (track-plan-notes (first (score-plan-tracks a)))) (nb (track-plan-notes (first (score-plan-tracks b)))))
    (check (equalp na nb))
    (check (not (= 0 (compiled-note-start (first na)))))
    (check (some (lambda (n) (eq :staccato (compiled-note-articulation n))) na))))

(deftest compiler-rejects-bad-statements-and-recursion
  (dolist (form '((score :bpm 0 (track :a (note 0 60 1 .5)))
                  (score (track :a (system "rm")) )
                  (score (phrase :a (clip :a)) (track :a (clip :a)))
                  (score (track :a (note 0 200 1 .5)))
                  (score (track :a (note 0 60 1 .5 :unknown t)))))
    (check (handler-case (progn (compile-score form) nil) (score-error () t)))))

(deftest stereo-render-effects-stems-and-deterministic-output
  (let* ((a (render-score (sample-score) :stems t :normalize t)) (b (render-score (sample-score)))
         (l (audio-result-left a)) (r (audio-result-right a)))
    (check= 24000 (audio-result-rate a))
    (check= (length l) (length r))
    (check (> (audio-result-rms a) .005))
    (check (< (audio-result-peak a) .900))
    (check (not (equalp l r)))
    (check= 2 (length (audio-result-stems a)))
    (check= (* 2 (length l)) (length (audio-result-interleaved-16 a)))
    (check= (length l) (audio-result-length b))))

(deftest export-and-wave-sample-round-trip
  (let* ((s (compile-score '(score :sample-rate 24000 :tail .1 (track :solo :instrument :flute (note 0 :a4 1 .6)))))
         (r (render-score s)))
    (uiop:with-temporary-file (:pathname wav :type "wav" :keep nil)
      (write-wav wav r)
      (let ((sample (load-wave-sample wav)))
        (check= 24000 (leaf-audio::wave-sample-rate sample))
        (check= (audio-result-length r) (length (leaf-audio::wave-sample-left sample)))
        (check (leaf-audio::wave-sample-right sample)))
      (let ((sampled (render-score (list :score :sample-rate 24000 :tail .1
                          (list :instrument :source :kind :sample :sample (namestring wav) :root :a4)
                          '(:track :t :instrument :source (:note 0 :a4 .5 .7))))))
        (check (> (audio-result-rms sampled) .001))))
    (uiop:with-temporary-file (:pathname midi :type "mid" :keep nil)
      (write-midi midi s)
      (with-open-file (f midi :element-type '(unsigned-byte 8))
        (check= "MThd" (coerce (loop repeat 4 collect (code-char (read-byte f))) 'string))))))

(deftest available-instruments-and-48k-default
  (check (>= (length (available-patches)) 15))
  (let ((s (compile-score '(score (track :t :instrument :grand-piano (note 0 :c4 1 .5))))))
    (check= 48000 (score-plan-rate s))))

(leaf:deftest spatial-gain-and-linked-peak-limiter
  (multiple-value-bind (gain pan) (leaf-audio:spatial-gain-pan 0 0 0 4 0)
    (leaf:check (> gain .8))
    (leaf:check-approx 1 pan))
  (multiple-value-bind (gain pan) (leaf-audio:spatial-gain-pan 0 0 0 40 0)
    (declare (ignore pan)) (leaf:check-approx 0 gain))
  (let ((l (make-array 4 :element-type 'single-float :initial-contents '(.1f0 2f0 .4f0 .1f0)))
        (r (make-array 4 :element-type 'single-float :initial-contents '(.1f0 1f0 .4f0 .1f0))))
    (leaf-audio:limit-stereo! l r 48000 :ceiling-db 0)
    (leaf:check (every (lambda (v) (<= (abs v) 1f0)) l))
    (leaf:check-approx 2 (/ (aref l 1) (aref r 1)))))
