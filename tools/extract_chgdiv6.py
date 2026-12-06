"""从 chgdiv6.ado（陈志豪，木兰宽松许可证 v2）中提取卦名、卦辞、爻辞，生成 data/yijing.tsv。

只需要运行一次。之后 data/yijing.tsv 由人工维护（补白话、修正断辞），
不要再重新运行，否则会覆盖已写好的白话。

用法：
    python tools/extract_chgdiv6.py <chgdiv6.ado 路径> data/yijing.tsv
"""
import csv
import re
import sys

POS_NAMES = {0: "卦辞", 1: "初", 2: "二", 3: "三", 4: "四", 5: "五", 6: "上"}


def main(src, dst):
    text = open(src, encoding="utf-8").read().replace("\r\n", "\n")

    names = dict(re.findall(r'local sym(\d{6}) "([^"]*)"', text))
    ci = dict(re.findall(r'local div(\d{6}_\d) "([^"]*)"', text))
    assert len(names) == 64, len(names)
    assert len(ci) == 64 * 7, len(ci)

    rows = []
    for bits_top_down, name in names.items():
        for k in range(7):
            raw = ci[f"{bits_top_down}_{k}"]
            head, body = raw.split(":", 1)
            jingwen = body.split("《象》")[0].strip()
            # chgdiv6 的 k：0=卦辞，1=上爻 … 6=初爻；我们用 pos：0=卦辞，1=初爻 … 6=上爻
            pos = 0 if k == 0 else 7 - k
            title = head.strip().replace("爻辞", "")
            rows.append([bits_top_down, pos, name, title, jingwen, "", ""])

    # 用九、用六（chgdiv6 中写在程序逻辑里）
    rows.append(["111111", 7, "乾", "乾卦 用九", "见群龙无首，吉。", "", ""])
    rows.append(["000000", 7, "坤", "坤卦 用六", "利，永贞。", "", ""])

    rows.sort(key=lambda r: (int(r[0], 2), r[1]))  # 按卦编号（第 0 位=初爻）排序
    with open(dst, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, delimiter="\t", lineterminator="\n")
        w.writerow(["bits", "pos", "name", "title", "jingwen", "duanci", "baihua"])
        w.writerows(rows)
    print(f"wrote {len(rows)} rows to {dst}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
