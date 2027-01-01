# Sending in an app

Anyone can add a free app. You need a GitHub account and nothing else. Testing on your own computer is optional.

## Send it in
1. Start from [Your first app](first-app.md) or [starter.lua](starter.lua). The [reference](apps.md) lists everything an app can do.
2. Put your GitHub user name on the `author` line.
3. Open [a new file in `apps`](https://github.com/adromero/ommatidion/new/main/apps?filename=myapp.lua). GitHub makes your own copy of the repository. Name the file with only a-z and 0-9, such as `myapp.lua`, and paste your app.
4. Choose **Propose changes**, then **Create pull request**.

The app is then tested with 500 random taps. The test looks for errors, overlapping or shortened text, and too much memory. Open **Details** next to the check to read the result and see pictures. To fix something, edit the file in your copy. The test runs again.

A person reads the code before it is added. After that it shows up on the [app page](https://adromero.github.io/ommatidion/) and in Get apps on the watch.

## Update it
Edit your file, raise `version`, and send it in the same way. Only the author can update an app.

## Test it yourself
With Python and `pip install ziglang`, from the repository folder:

```
python tools/try.py myapp.lua
```

Pictures end up in `build-try`.

## What is not accepted
- Apps that copy another product's name, art or sound without permission
- Ads, and anything that asks for passwords or card numbers
- Content that is hateful, sexual, or meant to harm someone
- Medical or safety promises

Apps can be removed later if a problem turns up. Use **Report** on the app page to tell us about one.
