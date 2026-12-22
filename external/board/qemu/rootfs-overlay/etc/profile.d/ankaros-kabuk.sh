# Etkileşimli kabuk: istem "kullanıcı@makine:klasör$ ", kullanıcı adı vurgu renginde (Terminal ve
# seri konsol). Renkler 24 bit, Terminal ve modern terminaller destekler. Terminal sistemin vurgu
# rengini ANKAROS_ACCENT_RGB ("r;g;b") ile verir (karar 0020), yoksa (seri konsol) Ankara Taşı.
ankaros_accent='192;103;78'
case "$ANKAROS_ACCENT_RGB" in
  *[!0-9\;]*|'') ;;
  *\;*\;*) ankaros_accent=$ANKAROS_ACCENT_RGB ;;
esac
PS1='\[\e[38;2;'"$ankaros_accent"'m\]\u@\h\[\e[0m\]:\w\$ '
unset ankaros_accent
# Terminal'de (xterm uyumlu) pencere ve sekme başlığı da istemle ayarlanır: "kullanıcı@makine: klasör".
# Terminal klasörü kabuğun /proc/<pid>/cwd'sinden okuyamıyor: /bin/sh Busybox, Busybox setuid kurulu ve
# böyle süreçlerin klasörünü aynı kullanıcı bile göremiyor. Linux konsolunda bu dizi bozuk görünür.
case "$TERM" in
  xterm*) PS1='\[\e]0;\u@\h: \w\a\]'"$PS1" ;;
esac
alias ls='ls --color=auto'
