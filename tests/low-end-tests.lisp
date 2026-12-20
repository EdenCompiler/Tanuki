(in-package :tanuki-tests)

(deftest low-end-preset-roundtrip-and-menu
  (let* ((s (tk-call "MAKE-SETTINGS" :graphics :low-end))
         (saved (tk-call "PLIST->SETTINGS" (tk-call "SETTINGS->PLIST" s)))
         (g (tk-call "GAME-WITH" (fresh-game) :settings s)))
    (check= :low-end (tk-call "SETTINGS-GRAPHICS" saved))
    (check= :performance (tk-call "SETTINGS-GRAPHICS" (tk-call "GAME-SETTINGS" (tk-call "CYCLE-GRAPHICS" g 1))))
    (check= :quality (tk-call "SETTINGS-GRAPHICS" (tk-call "GAME-SETTINGS" (tk-call "CYCLE-GRAPHICS" g -1))))))

(deftest low-end-lod-is-silhouette-preserving-and-stock-only
  (let* ((table (tk-call "LITE-STOCK-MESHES"))
         (r (registry)) (mesh (pmap-get (tk-call "GAME-MESH-CATALOGUE") :tanuki-head))
         (b (batch-of :proof mesh :toon (list (make-draw-inst))))
         (lite (tk-call "LITE-BATCH" b r))
         (nr (tk-call "REGISTRY-WITH" r :meshes (pmap-put (pmap-empty) :tanuki-head mesh))))
    (check (< (mesh-triangle-count (batch-mesh lite)) (* .5 (mesh-triangle-count mesh))))
    (check (eq (batch-data b) (batch-data lite)))
    (check= (batch-count b) (batch-count lite))
    (check (eq (tk-call "LITE-BATCH" b r) lite))
    (check (eq (tk-call "LITE-BATCH" b nr) b))
    (maphash (lambda (k m) (declare (ignore k)) (check (null (mesh-problems m)))) table)))

(deftest low-end-render-policy-does-not-edit-the-world
  (let* ((g (fresh-game))
         (low (tk-call "GAME-WITH" g :settings (tk-call "SETTINGS-WITH" (tk-call "GAME-SETTINGS" g) :graphics :low-end)))
         (w (world-of low)) (f (tk-call "GAME-FRAME" low))
         (g1 (idle g .5 .05)) (g2 (idle low .5 .05)))
    (check (eq w (world-of low)))
    (check (plusp (length (frame-batches f))))
    (check= (tk-call "HERO-HP" (tk-call "GAME-HERO" g1)) (tk-call "HERO-HP" (tk-call "GAME-HERO" g2)))
    (check-approx (tk-call "WORLD-CLOCK" (world-of g1)) (tk-call "WORLD-CLOCK" (world-of g2)))
    (check-approx (v3-dist (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g1))
                          (tk-call "PLAYER-POS" (tk-call "GAME-PLAYER" g2))) 0.0)))

(deftest low-end-retains-combat-warning-particles
  (let* ((g (tk-call "GAME-WITH" (fresh-game) :settings (tk-call "MAKE-SETTINGS" :graphics :low-end)))
         (attack (make-emitter :kind :leaf :duration 1.0 :count 60))
         (decor (make-emitter :kind :leaf :duration 0.0 :count 60))
         (f (tk-call "LIGHTER-WORLD-FRAME" (make-frame :emitters (list attack decor)) g)))
    (check= 60 (emitter-count (first (frame-emitters f))))
    (check (< (emitter-count (second (frame-emitters f))) 20))))

(deftest low-end-terrain-coarse-interior-keeps-exact-boundary
  (let* ((mesh (make-heightfield-mesh :test (lambda (x z) (* .15 (sin x) (cos z))) 32.0 32))
         (b (first (tk-call "TILE-TERRAIN-MESH" mesh 32)))
         (coarse (tk-call "COARSE-TERRAIN-TILE" b))
         (fine-v (mesh-data-vertices (batch-mesh b)))
         (low-v (mesh-data-vertices (batch-mesh coarse)))
         (points (make-hash-table :test #'equal)))
    (check (< (mesh-triangle-count (batch-mesh coarse)) (* .4 (mesh-triangle-count mesh))))
    (check (null (mesh-problems (batch-mesh coarse))))
    (loop for i from 0 below (length low-v) by +vertex-floats+ do
      (setf (gethash (coerce (subseq low-v i (+ i +vertex-floats+)) 'list) points) t))
    (loop for z from 0 to 32 do
      (loop for x from 0 to 32 when (or (member x '(0 32)) (member z '(0 32)))
            do (let ((i (* +vertex-floats+ (+ x (* 33 z)))))
                 (check (gethash (coerce (subseq fine-v i (+ i +vertex-floats+)) 'list) points)))))
    (check (eq coarse (tk-call "COARSE-TERRAIN-TILE" b)))))
