;;;; save.lisp — saving and loading, in three layers.
;;;;
;;;;   1. THE CODEC (pure): SNAPSHOT-GAME turns a game into plain data (numbers, symbols, strings, lists) and
;;;;      RESTORE-GAME turns that data back into a game, borrowing the registry, terrain and meshes of a game
;;;;      that is already running (they are rebuilt from the mods, never stored). WRITE-TEXT / READ-TEXT turn the
;;;;      data into a line of text and back, with the reader's eval switched off.
;;;;   2. THE FILES: slot files in a save directory, written to a temporary file first and renamed, so a crash
;;;;      never leaves half a save.
;;;;   3. THE OUTBOX: the game never touches the disk; it leaves requests in GAME-OUTBOX and the program around it
;;;;      calls PERFORM-REQUESTS after every step. That is the only place where the game's state and the disk meet.
;;;;
;;;; A save keeps the world (entities and their props, hero, flags, fog of the map, lore found) and the shrines
;;;; solved, where the tanuki stands and where the camera looks. It does not keep a spell in flight, an open card or
;;;; the rewind snapshot: loading always lands in the valley, exploring.

(in-package :tanuki)

(defvar *spell-clipboard-read* nil)
(defvar *spell-clipboard-write* nil)

(defparameter +save-version+ 3
  "1: the Hollow alone (a 40 x 40 chart). 2: Margins (80 x 80, 480 paces); 3: Frontier (80 x 80, 960 paces).")

(define-condition save-error (error)
  ((message :initarg :message :reader save-error-message))
  (:report (lambda (c stream) (write-string (save-error-message c) stream))))

(define-condition unsavable (error)
  ((value :initarg :value :reader unsavable-value))
  (:report (lambda (c stream) (format stream "cannot save ~S" (unsavable-value c)))))

;;; --- 1. The codec ---------------------------------------------------------------------------------------------------------

(defun encode-value (x)
  "X as readable data. Vectors become tagged lists; anything else that cannot be read back signals UNSAVABLE."
  (typecase x
    ((or number symbol string character) x)
    (cons (cons (encode-value (car x)) (encode-value (cdr x))))
    (v3 (list :%v3 (v3-x x) (v3-y x) (v3-z x)))
    (v4 (list :%v4 (v4-x x) (v4-y x) (v4-z x) (v4-w x)))
    (t (error 'unsavable :value x))))

(defun decode-value (x)
  "The inverse of ENCODE-VALUE."
  (cond ((and (consp x) (eq (car x) :%v3) (= (length x) 4)) (v3 (float (second x) 1.0) (float (third x) 1.0) (float (fourth x) 1.0)))
        ((and (consp x) (eq (car x) :%v4) (= (length x) 5))
         (v4 (float (second x) 1.0) (float (third x) 1.0) (float (fourth x) 1.0) (float (fifth x) 1.0)))
        ((consp x) (cons (decode-value (car x)) (decode-value (cdr x))))
        (t x)))

(defun encode-entity (e)
  "(id kind pos props): props that cannot be saved are simply left out."
  (list (entity-id e) (entity-kind e) (encode-value (entity-pos e))
        (loop for (key . value) in (pmap-to-alist (entity-props e))
              for encoded = (handler-case (encode-value value) (unsavable () :%unsavable))
              unless (eq encoded :%unsavable) collect (cons key encoded))))

(defun decode-entity (data)
  (destructuring-bind (id kind pos props) data
    (make-entity :id id :kind kind :pos (decode-value pos)
                 :props (fold (lambda (m kv) (pmap-put m (car kv) (decode-value (cdr kv)))) (pmap-empty) props))))

(defun hero->plist (h)
  (list :hp (hero-hp h) :max-hp (hero-max-hp h) :ink (hero-ink h) :max-ink (hero-max-ink h) :mon (hero-mon h)
        :praise (hero-praise h) :might (hero-might h) :ward-until (hero-ward-until h) :rice (hero-rice h) :pots (hero-pots h)))

(defun plist->hero (plist)
  (apply #'make-hero (loop for (k v) on plist by #'cddr append (list k (if (member k '(:ink :ward-until)) (float v 1.0) v)))))

(defun encode-world (w)
  (list :entities (mapcar #'encode-entity (world-entity-list w)) :next-id (world-next-id w)
        :time (world-time w) :clock (world-clock w) :zones (mapcar #'encode-value (world-zones w))
        :hero (hero->plist (world-hero w))
        :flags (loop for (key . value) in (pmap-to-alist (world-flags w))
                     collect (cons (encode-value key) (handler-case (encode-value value) (unsavable () nil))))
        :found (world-found w) :kills (world-kills w)))

(defun decode-world (data)
  (make-world :entities (fold (lambda (m e) (pmap-put m (entity-id e) e)) (pmap-empty) (mapcar #'decode-entity (getf data :entities)))
              :next-id (getf data :next-id 1) :time (float (getf data :time 0.0) 1.0) :clock (float (getf data :clock 0.0) 1.0)
              :zones (mapcar #'decode-value (getf data :zones))
              :hero (plist->hero (getf data :hero))
              :flags (fold (lambda (m kv) (pmap-put m (decode-value (car kv)) (decode-value (cdr kv)))) (pmap-empty) (getf data :flags))
              :found (getf data :found) :kills (getf data :kills 0)))

(defun save-header (g stamp)
  "What the Load screen shows about a save. STAMP is a universal time."
  (let ((registry (game-registry g)) (world (game-world g)) (quest (current-quest g)))
    (list :stamp stamp :traveler-name (traveler-name world) :atlas-region (campaign-atlas-region-id world) :atlas-region-title (campaign-atlas-title (campaign-atlas-region-id world)) :world-seed 0 :time (game-time g) :shrines (length (game-solved g)) :shrine-total (length (registry-shrine-order registry))
          :lore (length (world-found world)) :lore-total (length (registry-fragments registry))
          :difficulty (difficulty-of world) :chapter (cond ((living-world-p world) "The Living World") ((and *chapter-release* (pilgrimage-p world)) (if (pilgrimage-complete-p world) "Chapter I complete" (if quest (format nil "Chapter I: ~A" (quest-title quest)) "Chapter I"))) (quest (quest-title quest)) ((demo-p world) "The Lantern Accord complete") (t "The sentence is whole"))
          :mods (registry-mods registry))))

(defun snapshot-game (g &key (stamp 0))
  "PURE: G as plain, readable data."
  (let ((player (game-player g)) (rig (game-rig g)))
    (list :tanuki-save +save-version+
          :header (save-header g stamp)
          :time (game-time g) :cast-count (game-cast-count g) :solved (game-solved g)
          :player (list :pos (encode-value (player-pos player)) :yaw (player-yaw player))
          :rig (list :yaw (rig-yaw rig) :pitch (rig-pitch rig))
          :world (encode-world (game-world g)))))

(defun widen-fog (fog)
  "PURE: the fog of a version 1 save (a 40 x 40 grid of cells, each six paces wide, over the Hollow) laid onto the
80 x 80 grid of the whole world, where the Hollow is the middle 40 x 40."
  (loop for i below 1600
        when (logbitp i fog)
          sum (ash 1 (chart-index (+ 20 (mod i 40)) (+ 20 (floor i 40)))) into wide
        finally (return (or wide 0))))

(defun expand-frontier-fog (fog)
  "Old 6-pace cells map into the corresponding 12-pace cell, centred on the
same stone circle. Existing explored places stay explored."
  (loop with wide = 0 for i below 6400 when (logbitp i fog)
        do (setf wide (logior wide (ash 1 (chart-index (+ 20 (floor (mod i 80) 2)) (+ 20 (floor (floor i 80) 2))))))
        finally (return wide)))

(defun migrate-world (registry world version)
  "Preserve old entity IDs and progress. Add only new frontier placements; v1
also lacks the previously added Margins. Reproject the chart, not coordinates."
  (if (>= version 3) world
    (heritage-ensure-sites registry
      (let* ((old-fog (world-flag world :fog 0))
             (w (world-set-flag (world-set-flag world :fog (expand-frontier-fog (if (= version 1) (widen-fog old-fog) old-fog))) :fog-cell nil)))
        (fold (lambda (w e)
                (if (and (not (eq (entity-kind e) :heritage-site)) (if (= version 1) (>= (xz-distance (entity-pos e) (v3 0.0 0.0 0.0)) 100.0)
                        (or (entity-prop e :frontier) (eq (entity-kind e) :frontier-folk)
                            (and (entity-prop e :frag) (> (xz-distance (entity-pos e) (v3 0.0 0.0 0.0)) 240.0)))))
                    (apply #'world-add w (entity-kind e) (entity-pos e)
                           (loop for (key . value) in (pmap-to-alist (entity-props e)) append (list key value)))
                    w))
              w (world-entity-list (build-world registry)))))))

(defun restore-game (g data)
  "PURE: a game in the state DATA describes, built on the registry, terrain and settings of G.
Signals SAVE-ERROR when DATA is not a save this version understands."
  (unless (and (consp data) (eq (first data) :tanuki-save) (integerp (second data)))
    (error 'save-error :message "that is not a Tanuki save"))
  (when (> (second data) +save-version+)
    (error 'save-error :message (format nil "that save is from a newer version (~D)" (second data))))
  (let* ((fields (cddr data)) (world (migrate-world (game-registry g) (decode-world (getf fields :world)) (second data)))
         ;; R57: serpent is an Extras actor, never a story actor. The
         ;; migration changes only the active physical representation;
         ;; all progress, world records and former lineage remain intact.
         (old-serpent (serpent-p world))
         (world (cond ((and old-serpent (pilgrimage-p world) (not (campaign-p world)))
                       (error 'save-error :message "This older Serpent story save is preserved unchanged. Load a Tanuki save or begin a new campaign."))
                      (old-serpent (world-set-flag (world-set-flag world :legacy-campaign-race :serpent) :hero-race :tanuki))
                      (t world)))
         (g (dungeon-restore-geometry g world))
         (world (repair-lantern-pigment world))
         (world (journey-sync (progression-initialize world) (getf fields :solved)))
         (world (skill-restore-old-tree (if (or (dungeon-active-p world) (campaign-atlas-remote-p world)) world (heritage-ensure-sites (game-registry g) world))))
         (world (if (and (not (dungeon-active-p world)) (not (campaign-atlas-remote-p world)) (civic-growth-p world)) (life-initialize world) world))
         (time (float (getf fields :time 0.0) 1.0))
         (pos (ruin-recover-position (game-terrain g) (decode-value (getf (getf fields :player) :pos)))) (yaw (float (getf (getf fields :player) :yaw 0.0) 1.0))
         (rig (getf fields :rig)))
    (game-with g :registry (cond ((and (fboundp 'campaign-p) (campaign-p world)) (campaign-registry (game-registry g))) ((pilgrimage-p world) (pilgrimage-registry (game-registry g) (hero-race world))) (t (game-registry g))) :mode :explore :scene '() :queue '() :menu 0 :tab 0 :casts '() :snapshot nil :editor (make-editor) :coach nil :duel nil :trial nil
                 :pace :normal :beat 0.0 :shake 0.0
                 :toast (if old-serpent "This Serpent adventure now resumes as Poko. Your world, progress and original lineage are preserved." "")
                 :toast-at time :toast-until (if old-serpent (+ time 8f0) -1.0) :hurt-at -10.0
                 :time time :selected-race (hero-race world) :world (world-with world :time time) :solved (getf fields :solved)
                 :cast-count (getf fields :cast-count 0)
                 :won (if (and (not (living-world-p world)) (world-flag world :won)) (- time 100.0) nil)
                 :player (make-player :pos pos :yaw yaw)
                 :rig (rig-with (start-rig) :yaw (float (getf rig :yaw 1.89) 1.0) :pitch (float (getf rig :pitch 0.38) 1.0)
                                            :focus (v3 (v3-x pos) (+ (v3-y pos) 1.5) (v3-z pos))))))

(defun write-text (data)
  "DATA as one line of text that READ-TEXT reads back."
  (with-standard-io-syntax
    (let ((*package* (find-package :tanuki)) (*print-pretty* nil)) (prin1-to-string data))))

(defun read-text (string)
  (with-standard-io-syntax
    (let ((*package* (find-package :tanuki)) (*read-eval* nil))
      (handler-case (read-from-string string)
        (error () (error 'save-error :message "the file is damaged"))))))

;;; --- 2. The files ---------------------------------------------------------------------------------------------------------

(defun default-save-directory ()
  "Where saves and settings live: the user's data folder, in a folder of our own."
  (merge-pathnames "tanuki/" (uiop:xdg-data-home)))

(defun slot-path (directory slot)
  (merge-pathnames (if (eq slot :auto) "autosave.sav" (format nil "slot-~D.sav" slot)) (uiop:ensure-directory-pathname directory)))

(defun write-text-file (path text)
  "Write TEXT to PATH by way of a temporary file, so the old file is replaced in one step."
  (ensure-directories-exist path)
  (let ((temporary (make-pathname :type "tmp" :defaults path)))
    (with-open-file (out temporary :direction :output :if-exists :supersede :external-format :utf-8)
      (write-string text out) (terpri out))
    (uiop:rename-file-overwriting-target temporary path)))

(defun read-text-file (path)
  (unless (probe-file path) (error 'save-error :message "there is nothing in that slot"))
  (read-text (uiop:read-file-string path :external-format :utf-8)))

(defun scan-saves (directory)
  "((slot . header) ...) for every readable save in DIRECTORY."
  (loop for slot in '(:auto 1 2 3)
        for data = (handler-case (and (probe-file (slot-path directory slot)) (read-text-file (slot-path directory slot))) (error () nil))
        when (and (consp data) (eq (first data) :tanuki-save)) collect (cons slot (getf (cddr data) :header))))

(defun settings->plist (s)
  (list :shake (settings-shake s) :reduced-flashes (settings-reduced-flashes s) :minimap (settings-minimap s) :minimap-range (settings-minimap-range s) :hints (settings-hints s) :full-hud (settings-full-hud s) :hud-layout (settings-hud-layout s) :language (settings-language s) :weather (settings-weather s) :tutorial (settings-tutorial s)
        :graphics (settings-graphics s) :dialogue-speed (settings-dialogue-speed s) :master-volume (settings-master-volume s) :music-volume (settings-music-volume s) :ambience-volume (settings-ambience-volume s) :effects-volume (settings-effects-volume s) :performance-meter (settings-performance-meter s) :difficulty (settings-difficulty s) :duels (settings-duels s) :trials (settings-trials s)))
(defun audio-volume-setting (plist key default)
  (let ((v (getf plist key default))) (if (realp v) (max 0 (min 100 (round v))) default)))
(defun plist->settings (plist)
  (make-settings :shake (getf plist :shake t) :reduced-flashes (getf plist :reduced-flashes nil) :minimap (getf plist :minimap t) :minimap-range (let ((r (getf plist :minimap-range :close))) (if (member r '(:close :trail :wide)) r :close)) :hints (getf plist :hints t) :full-hud (getf plist :full-hud nil) :hud-layout (let ((v (getf plist :hud-layout :auto))) (if (member v '(:auto :exploration :combat :programmer)) v :auto)) :language (let ((lang (getf plist :language :en))) (if (member lang '(:en :pt-br)) lang :en)) :weather (getf plist :weather t)
                 :dialogue-speed (let ((speed (getf plist :dialogue-speed :normal))) (if (member speed +dialogue-speeds+) speed :normal))
                 :master-volume (audio-volume-setting plist :master-volume 85) :music-volume (audio-volume-setting plist :music-volume 70)
                 :ambience-volume (audio-volume-setting plist :ambience-volume 65) :effects-volume (audio-volume-setting plist :effects-volume 85)
                 :performance-meter (getf plist :performance-meter nil) :graphics (let ((q (getf plist :graphics :performance))) (if (member q '(:quality :balanced :performance :low-end)) q :performance)) :tutorial (getf plist :tutorial nil) :difficulty (getf plist :difficulty :normal) :duels (getf plist :duels '()) :trials (getf plist :trials '())))

(defun settings-path (directory) (merge-pathnames "settings.txt" (uiop:ensure-directory-pathname directory)))

(defun read-settings-file (directory)
  "The saved settings, or the defaults when there are none (or they are unreadable)."
  (handler-case (plist->settings (read-text-file (settings-path directory))) (error () (make-settings))))

;;; --- 3. The outbox ------------------------------------------------------------------------------------------------------

(defun mods-fingerprint (mods-directory)
  "What the mods folder looks like on disk right now: (file . when it was last written) for every file in it, in order. NIL if there is no folder."
  (when (and mods-directory (probe-file mods-directory))
    (sort (loop for file in (directory (merge-pathnames "**/*.*" (uiop:ensure-directory-pathname mods-directory)))
                collect (cons (namestring file) (ignore-errors (file-write-date file))))
          #'string< :key #'car)))

(defun reload-workshop (g mods-directory &key force)
  "G with the Workshop's stage offering whatever the mods folder holds now, if it has changed since the Workshop last looked (or whatever FORCE says).
A mod that will not load is reported on the stage and the rest are kept, so a typo in the file being written never empties it."
  (let ((w (game-workshop g)) (fingerprint (mods-fingerprint mods-directory)))
    (cond ((null w) g)
          ((null mods-directory) (game-say g "There is no mods folder to read." 3.0))
          ((and (not force) (equal fingerprint (workshop-stamp w))) g)
          (t (multiple-value-bind (mods problems) (load-mods mods-directory)
               (handler-case
                   (let ((registry (make-registry-with mods)))
                     (game-with g :workshop (workshop-reloaded w :registry registry :meshes (registry-catalogue registry) :surfaces (registry-surface-table registry)
                                                                 :problems problems :stamp fingerprint)))
                 (error (c) (game-with g :workshop (workshop-with w :stamp fingerprint
                                                                    :problems (append problems (list (cons "the mods together" (remove #\Newline (princ-to-string c)))))
                                                                    :reloads (1+ (workshop-reloads w)))))))))))

(defun save-success-notification (g slot)
  "A routine automatic save must not consume a newly earned story card.
Manual saves and save errors retain their explicit feedback."
  (if (and (eq slot :auto) (fboundp 'presentation-event) (presentation-event g))
      g
      (game-say g (if (eq slot :auto) "Autosaved." (format nil "Saved to ~(~A~)." (slot-label slot)))
                (if (eq slot :auto) 2.0 3.0))))

(defun perform-request (g request directory stamp &optional mods-directory)
  "Carry out one request from the game's outbox; the new game says how it went in a toast."
  (handler-case
      (ecase (first request)
        (:scan (game-with g :slots (scan-saves directory)))
        (:copy-spell
         (if *spell-clipboard-write*
             (progn (funcall *spell-clipboard-write* (second request))
                    (grimoire-note g "Spell code copied. Share it with another player."))
             (grimoire-note g "Clipboard unavailable.")))
        (:paste-spell
         (if *spell-clipboard-read*
             (receive-shared-spell g (funcall *spell-clipboard-read*))
             (grimoire-note g "Clipboard unavailable.")))
        (:watch-mods (reload-workshop g mods-directory))
        (:reload-mods (let ((g (reload-workshop g mods-directory :force t)))
                        (if (and mods-directory (null (workshop-problems (game-workshop g)))) (game-say g "Mods read again." 2.0) g)))
        (:settings (write-text-file (settings-path directory) (write-text (settings->plist (game-settings g)))) g)
        (:photo (let* ((photo (game-photo g)) (n (1+ (photo-count photo))) (path (photo-file directory stamp n)))
                  (ensure-directories-exist path)
                  (game-say (game-with g :photo (photo-with photo :path (namestring path) :count n))
                            (format nil "Photograph saved: ~A" (file-namestring path)) 4.0)))
        (:save (let ((slot (second request)))
                 (when (side-trip-p g) (error "Side modes do not write story saves"))
                 (write-text-file (slot-path directory slot) (write-text (snapshot-game g :stamp stamp)))
                 (save-success-notification (game-with g :slots (scan-saves directory)) slot)))
        (:load (when (side-trip-p g) (error "Return to title before loading a story save"))
                (let* ((slot (second request)) (data (read-text-file (slot-path directory slot)))
                      (mods (getf (getf (cddr data) :header) :mods)) (now (registry-mods (game-registry g)))
                      (restored (restore-game g data)))
                 (if (and (world-flag (game-world restored) :legacy-campaign-race)
                          (plusp (length (game-toast restored))))
                     restored
                     (game-say restored
                               (format nil "Loaded ~(~A~).~:[~; (Some mods differ from the ones this save was made with.)~]" (slot-label slot) (and mods (not (equal mods now))))
                               4.0)))))
    (error (c) (game-say g (if (typep c 'save-error) (save-error-message c) (format nil "Could not ~(~A~): ~A" (first request) c)) 6.0))))

(defun perform-requests (g directory &key (stamp (get-universal-time)) mods-directory)
  "Carry out everything in G's outbox, oldest first. Returns the new game with an empty outbox. MODS-DIRECTORY is where the Workshop reads mods from."
  (if (null (game-outbox g))
      g
      (fold (lambda (g request) (perform-request g request directory stamp mods-directory))
            (game-with g :outbox '()) (reverse (game-outbox g)))))
