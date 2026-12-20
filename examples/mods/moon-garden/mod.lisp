;;;; The manifest loads models and spells first; this file assembles content.
(tanuki-api/content:define-mod moon-garden
    (:author "Dev" :license "MIT" :version "1.0.0" :api 2 :requires (core shrines combat visuals world-script)
     :doc "A small, self-contained example of the modular API.")
  (garden-light-installer)
  (tanuki-api/content:add-model (mod-id :moon-garden :beacon)
    (lambda (entity root time since)
      (declare (ignore entity since))
      (garden-beacon-model root time)))
  (tanuki-api/quests:add-placement (mod-id :moon-garden :beacon) -5.5 5.5)
  (tanuki-api/quests:add-placement :lantern -4.0 5.5 :lit nil :sdk-lantern t)
  (tanuki-api/quests:add-fragment :id (mod-id :moon-garden :note)
    :title "The Moon Garden" :text "My garden shares its light without asking a name."
    :pos (v3 -6.0 0.0 5.5))
  (tanuki-api/quests:add-quest :id (mod-id :moon-garden :quest)
    :title "Find the Moon Garden" :text "Look for the glowing beacon beside the opening courtyard."
    :side t :done (lambda (world solved)
                    (declare (ignore solved))
                    (member (mod-id :moon-garden :note) (world-found world))))
  (tanuki-api/content:add-translation :pt-br "The Moon Garden" "O Jardim Lunar")
  (tanuki-api/content:add-translation :pt-br "My garden shares its light without asking a name."
    "Meu jardim compartilha sua luz sem perguntar nomes.")
  (tanuki-api/content:add-translation :pt-br "Find the Moon Garden" "Encontre o Jardim Lunar")
  (tanuki-api/content:add-translation :pt-br "Look for the glowing beacon beside the opening courtyard."
    "Procure o farol brilhante ao lado do pátio inicial."))
