#!/bin/sh
# Bir commit için main'de derlenip açılış testini geçmiş imaj var mı? Varsa İmaj koşusunun numarasını yazar,
# yoksa boş çıktı verir: imaj.yml sürüm etiketinde aynı kodu ikinci kez derlemesin.
#
#   ./scripts/ci-hazir-imaj.sh <commit>
#
# main'deki koşu sürüyorsa bitmesi beklenir (etiket çoğu zaman PR birleşir birleşmez konur). Koşu başarısız
# olduysa, iptal edildiyse ya da imaj dosyaları silindiyse (14 gün) boş çıktı verir, etikette derlenir.
#
# $GITHUB_REPOSITORY depo, $BEKLEME_ARALIGI saniye (varsayılan 60), $BEKLEME_SAYISI deneme (varsayılan 330:
# işin 6 saatlik sınırından önce biter).
set -eu

commit=$1
depo=${GITHUB_REPOSITORY:-DyrALT/ankaros}
aralik=${BEKLEME_ARALIGI:-60}
kalan=${BEKLEME_SAYISI:-330}
# Etiket, birleştirmenin hemen ardından gelirse main'deki koşu birkaç saniye listede görünmeyebilir
kayit_bekle=3

bilgi() { echo "$*" >&2; }

while [ "$kalan" -gt 0 ]; do
  kalan=$((kalan - 1))
  # pull_request elenir: çataldaki bir dalın adı da main olabilir
  if ! kosular=$(gh api "repos/$depo/actions/workflows/imaj.yml/runs?branch=main&head_sha=$commit&per_page=50" \
    --jq '.workflow_runs[] | select(.event != "pull_request") | "\(.id) \(.status) \(.conclusion // "-")"'); then
    bilgi "GitHub'a sorulamadı, yeniden denenecek"
    sleep "$aralik"
    continue
  fi

  for id in $(echo "$kosular" | awk '$2 == "completed" && $3 == "success" { print $1 }'); do
    adet=$(gh api "repos/$depo/actions/runs/$id/artifacts?per_page=100" --jq \
      '[.artifacts[] | select(.expired | not) | .name | select(. == "ankaros-qemu-aarch64" or . == "ankaros-qemu-x86_64")] | unique | length') || adet=0
    if [ "$adet" = 2 ]; then
      bilgi "Hazır imaj: https://github.com/$depo/actions/runs/$id"
      echo "$id"
      exit 0
    fi
    bilgi "$id başarılı ama iki imajı da bulunamadı"
  done

  if echo "$kosular" | awk '$2 != "" && $2 != "completed" { var = 1 } END { exit !var }'; then
    bilgi "main'deki koşu sürüyor, bekleniyor"
  elif [ -z "$kosular" ] && [ "$kayit_bekle" -gt 0 ]; then
    kayit_bekle=$((kayit_bekle - 1))
    bilgi "main'de bu commit için koşu yok, bir daha bakılacak"
  else
    break
  fi
  sleep "$aralik"
done
bilgi "Hazır imaj yok, etikette derlenecek"
