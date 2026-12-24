;;;; Integer stream backend: exact little-endian byte-plane expansion.
;;;; Emits trusted kernels at build time, no C compiler on Android.
(in-package :leaf-native)
(defun emit-column-decoder (s &key (stride 48))
  (assert (and (integerp stride) (<= 4 stride 512) (zerop (mod stride 4))))
  (format s "define i32 @leaf_pack_abi() nounwind { ret i32 1 }~%")
  (format s "define void @leaf_unpack_column(i64 %n, ptr noalias %out, ptr readonly %col, i64 %lane, i32 %mode) nounwind {~%entry:~%  %empty = icmp eq i64 %n, 0~%  br i1 %empty, label %exit, label %dispatch~%dispatch:~%  %start = mul i64 %lane, 4~%  %plane2 = shl i64 %n, 1~%  %plane3 = add i64 %plane2, %n~%  switch i32 %mode, label %exit [ i32 0, label %raw.start i32 1, label %xor.start i32 2, label %delta.start i32 3, label %constant.start ]~%")
  (loop for mode in '("raw" "xor" "delta" "constant") do
    (flet ((line (fmt &rest args) (apply #'format s fmt args) (terpri s)))
      (line "~A.start:" mode)
      (when (string= mode "constant") (line "  %const.bits = load i32, ptr %col, align 1"))
      (line "  br label %~A.loop" mode)
      (line "~A.loop:" mode)
      (line "  %~A.i = phi i64 [ 0, %~A.start ], [ %~A.next, %~A.loop ]" mode mode mode mode)
      (when (member mode '("xor" "delta") :test #'string=)
        (line "  %~A.prev = phi i32 [ 0, %~A.start ], [ %~A.bits, %~A.loop ]" mode mode mode mode))
      (if (string= mode "constant")
          (line "  %~A.bits = add i32 %const.bits, 0" mode)
          (progn
            (dotimes (byte 4)
              (if (= byte 0)
                  (line "  %~A.idx~D = add i64 %~A.i, 0" mode byte mode)
                  (line "  %~A.idx~D = add i64 %~A.i, ~A" mode byte mode (nth byte '("" "%n" "%plane2" "%plane3"))))
              (line "  %~A.ptr~D = getelementptr inbounds i8, ptr %col, i64 %~A.idx~D" mode byte mode byte)
              (line "  %~A.byte~D = load i8, ptr %~A.ptr~D, align 1" mode byte mode byte)
              (line "  %~A.ext~D = zext i8 %~A.byte~D to i32" mode byte mode byte)
              (when (plusp byte) (line "  %~A.sh~D = shl i32 %~A.ext~D, ~D" mode byte mode byte (* 8 byte))))
            (line "  %~A.lo = or i32 %~A.ext0, %~A.sh1" mode mode mode)
            (line "  %~A.hi = or i32 %~A.sh2, %~A.sh3" mode mode mode)
            (line "  %~A.code = or i32 %~A.lo, %~A.hi" mode mode mode)
            (cond ((string= mode "xor") (line "  %~A.bits = xor i32 %~A.prev, %~A.code" mode mode mode))
                  ((string= mode "delta") (line "  %~A.bits = add i32 %~A.prev, %~A.code" mode mode mode))
                  (t (line "  %~A.bits = add i32 %~A.code, 0" mode mode)))))
      (line "  %~A.base = mul i64 %~A.i, ~D" mode mode stride)
      (line "  %~A.off = add i64 %~A.base, %start" mode mode)
      (line "  %~A.dst = getelementptr inbounds i8, ptr %out, i64 %~A.off" mode mode)
      (line "  store i32 %~A.bits, ptr %~A.dst, align 1" mode mode)
      (line "  %~A.next = add nuw i64 %~A.i, 1" mode mode)
      (line "  %~A.done = icmp eq i64 %~A.next, %n" mode mode)
      (line "  br i1 %~A.done, label %exit, label %~A.loop" mode mode)))
  (format s "exit:~%  ret void~%}~%~%"))
(defun emit-index-decoder (s)
  "Bounded ZigZag varints: returns failure on truncation, overlong codes or overflow."
  (write-string "define i32 @leaf_unpack_index_delta(i64 %n, ptr noalias %out, ptr readonly %src, i64 %len) nounwind {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %zero, label %index
zero:
  %zero.ok = icmp eq i64 %len, 0
  %zero.result = select i1 %zero.ok, i32 0, i32 1
  ret i32 %zero.result
index:
  %i = phi i64 [ 0, %entry ], [ %i.next, %store ]
  %start = phi i64 [ 0, %entry ], [ %pos.next, %store ]
  %prev = phi i64 [ 0, %entry ], [ %ix, %store ]
  br label %varint
varint:
  %pos = phi i64 [ %start, %index ], [ %pos.next, %continue ]
  %shift = phi i64 [ 0, %index ], [ %shift.next, %continue ]
  %code = phi i64 [ 0, %index ], [ %combined, %continue ]
  %in.bounds = icmp ult i64 %pos, %len
  br i1 %in.bounds, label %read, label %fail
read:
  %ptr = getelementptr inbounds i8, ptr %src, i64 %pos
  %byte = load i8, ptr %ptr, align 1
  %low = and i8 %byte, 127
  %wide = zext i8 %low to i64
  %part = shl i64 %wide, %shift
  %combined = or i64 %code, %part
  %pos.next = add i64 %pos, 1
  %done = icmp ult i8 %byte, 128
  br i1 %done, label %decode, label %continue
continue:
  %shift.next = add i64 %shift, 7
  %allowed = icmp ult i64 %shift.next, 35
  br i1 %allowed, label %varint, label %fail
decode:
  %half = lshr i64 %combined, 1
  %sign = and i64 %combined, 1
  %neg = sub i64 0, %sign
  %delta = xor i64 %half, %neg
  %ix = add i64 %prev, %delta
  %valid = icmp ule i64 %ix, 4294967295
  br i1 %valid, label %store, label %fail
store:
  %dst = getelementptr inbounds i32, ptr %out, i64 %i
  %narrow = trunc i64 %ix to i32
  store i32 %narrow, ptr %dst, align 4
  %i.next = add i64 %i, 1
  %last = icmp eq i64 %i.next, %n
  br i1 %last, label %finish, label %index
finish:
  %all = icmp eq i64 %pos.next, %len
  %result = select i1 %all, i32 0, i32 1
  ret i32 %result
fail:
  ret i32 1
}

" s))
(defun emit-near-query (s)
  "Stable stream compaction for strict float32 spatial queries. No approximate
sqrt or reordered effects, and the exact distance is returned to Lisp."
  (write-string "define i64 @leaf_near_xz(i64 %n, ptr noalias writeonly %ord, ptr noalias writeonly %dist, ptr readonly %xs, ptr readonly %zs, float %px, float %pz, float %range, i32 %strict) nounwind {
entry:
  %empty = icmp eq i64 %n, 0
  %strictp = icmp ne i32 %strict, 0
  br i1 %empty, label %zero, label %loop
zero:
  ret i64 0
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %advance ]
  %count = phi i64 [ 0, %entry ], [ %nextcount, %advance ]
  %xp = getelementptr inbounds float, ptr %xs, i64 %i
  %zp = getelementptr inbounds float, ptr %zs, i64 %i
  %x = load float, ptr %xp, align 4
  %z = load float, ptr %zp, align 4
  %dx = fsub float %x, %px
  %dz = fsub float %z, %pz
  %xx = fmul float %dx, %dx
  %zz = fmul float %dz, %dz
  %sq = fadd float %xx, %zz
  %d = call float @llvm.sqrt.f32(float %sq)
  %lt = fcmp olt float %d, %range
  %le = fcmp ole float %d, %range
  %pass = select i1 %strictp, i1 %lt, i1 %le
  br i1 %pass, label %write, label %advance
write:
  %ip = getelementptr inbounds i32, ptr %ord, i64 %count
  %dp = getelementptr inbounds float, ptr %dist, i64 %count
  %i32 = trunc i64 %i to i32
  store i32 %i32, ptr %ip, align 4
  store float %d, ptr %dp, align 4
  %added = add nuw i64 %count, 1
  br label %advance
advance:
  %nextcount = phi i64 [ %added, %write ], [ %count, %loop ]
  %next = add nuw i64 %i, 1
  %done = icmp eq i64 %next, %n
  br i1 %done, label %exit, label %loop
exit:
  ret i64 %nextcount
}

" s))
