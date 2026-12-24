import pathlib,subprocess
root=pathlib.Path(__file__).resolve().parent.parent
cli=root/'build/kana_cli'
small='kana-44k-tiny.krd';mid='kana-135k.krd'
cases=[
(small,'今日は良い天気です。','spoken',0,'きょーわよいてんきです。'),
(small,'今日は東京へ出張します。','pure',0,'きょおわとおきょおえしゅっちょおします。'),
(mid,'広島県尾道市','spoken',0,'ひろしまけんおのみちし'),
(mid,'過度な温度上昇を検知しました。これ以上、まきを追加しないでください。','spoken',0,'かどなおんどじょーしょーをけんちしました。これいじょー、まきをついかしないでください。'),
(mid,'本日のご利用ありがとうございます。','pure',0,'ほんじつのごりよおありがとおございます。'),
(mid,'ESP32で日本語を読み上げます。2026年です。','koyori',0,'ESP32でにほんごをよみあげます。2026年です。'),
(mid,'１２３ＡＢＣ','koyori',0,'123ABC'),
(mid,'12月24日午後3時','spoken',1,'12つき24にちごご3じ'),
]
for d,s,m,code,out in cases:
 r=subprocess.run([str(cli),str(root/'dictionaries'/d),s,m],capture_output=True,text=True)
 assert (r.returncode,r.stdout.rstrip('\n'))==(code,out),(s,r.stdout,r.stderr)
print(f'{len(cases)} official-dictionary regression checks PASS')
