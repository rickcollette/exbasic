FUNC Join$(A$, B$)
  LOCAL R$
  R$ = A$
  R$ =+ B$
  RETURN R$
ENDFUNC

PRINT Join$("ab", "cd")
