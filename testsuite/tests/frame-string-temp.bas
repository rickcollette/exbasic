FUNC Join$(A$, B$)
  LOCAL R$
  R$ = A$ + B$
  RETURN R$
ENDFUNC

PRINT Join$("ab", "cd")
