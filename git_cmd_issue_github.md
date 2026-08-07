Excellent idea. This is actually interview-worthy because it demonstrates that you understand **Git, GitHub, SSH authentication, Deploy Keys, and troubleshooting**, not just how to copy commands from Stack Overflow. Most developers eventually end up debugging SSH authentication. You just happened to do it before your first coffee wore off.

---

# GitHub SSH Authentication Setup & Troubleshooting

## Objective

Configure GitHub authentication using **SSH** so that all current and future repositories can be pushed without using passwords or Personal Access Tokens (PAT).

---

# Initial Problem

After creating the repository:

```bash
git init

git add .

git commit -m "Add Mini OpenBMC Dashboard project"

git branch -M main

git remote add origin https://github.com/SysEngRahul/embedded-system-projects.git
```

Trying to push:

```bash
git push -u origin main
```

Result:

```text
Username for 'https://github.com':
Password for 'https://github.com':

remote: Invalid username or token.
Password authentication is not supported for Git operations.
fatal: Authentication failed
```

---

## Cause

GitHub removed password authentication over HTTPS.

Git operations now require either:

* Personal Access Token (PAT)
* SSH Authentication

---

# Step 1 : Verify Existing SSH Keys

```bash
ls -la ~/.ssh
```

Output

```
config
id_ed25519
id_ed25519.pub
known_hosts
```

---

# Step 2 : Start SSH Agent

```bash
eval "$(ssh-agent -s)"
```

Example

```
Agent pid 110882
```

---

# Step 3 : Load Existing SSH Key

```bash
ssh-add ~/.ssh/id_ed25519
```

Verify

```bash
ssh-add -l
```

---

# Step 4 : Test SSH Authentication

```bash
ssh -T git@github.com
```

Unexpected Result

```
Hi SysEngRahul/c-unit-testing-with-coverage!
```

---

# Problem Analysis

Normally SSH should return

```
Hi SysEngRahul!
```

Instead GitHub authenticated using

```
SysEngRahul/c-unit-testing-with-coverage
```

which indicated that the SSH key was **not an account authentication key**.

---

# Root Cause

The original key

```
~/.ssh/id_ed25519
```

was configured as a

## Deploy Key

for

```
c-unit-testing-with-coverage
```

A Deploy Key belongs to **one repository only**, not the GitHub account.

Architecture

```
Laptop
   │
id_ed25519
   │
Deploy Key
   │
Repository
```

---

# Deploy Key vs Authentication Key

## Deploy Key

* Repository specific
* Cannot be shared across repositories
* Mostly used for CI/CD servers
* Build machines
* Production systems

Architecture

```
SSH Key
    │
    ▼
Repository
```

---

## Authentication Key

* Attached to GitHub Account
* Works with every repository owned by the account

Architecture

```
SSH Key
      │
      ▼
GitHub Account
      │
      ├── Repo A
      ├── Repo B
      ├── Repo C
      └── Repo N
```

---

# Decision

Since this is a personal development laptop,

**Deploy Key was unnecessary.**

The goal became

```
One Laptop

↓

One SSH Key

↓

GitHub Account

↓

All repositories
```

---

# Step 5 : Generate New SSH Key

```bash
ssh-keygen -t ed25519 \
-C "rahul.upadhyay.etc@gmail.com" \
-f ~/.ssh/id_ed25519_github
```

Files created

```
id_ed25519_github

id_ed25519_github.pub
```

---

# Step 6 : Add New Key to SSH Agent

```bash
ssh-add ~/.ssh/id_ed25519_github
```

Verify

```bash
ssh-add -l
```

---

# Step 7 : Add Public Key to GitHub

Copy key

```bash
cat ~/.ssh/id_ed25519_github.pub
```

GitHub

```
Profile

↓

Settings

↓

SSH and GPG Keys

↓

New SSH Key
```

Paste the copied public key.

---

# Step 8 : Configure SSH

Edit

```bash
nano ~/.ssh/config
```

Configuration

```text
Host github.com
    HostName github.com
    User git
    IdentityFile ~/.ssh/id_ed25519_github
    IdentitiesOnly yes

Host 192.168.122.52
    HostName 192.168.122.52
    User rahul_vm
```

Purpose

When connecting to GitHub,

always use

```
id_ed25519_github
```

---

# Step 9 : Verify Which SSH Key Was Being Used

```bash
ssh -vT git@github.com
```

Important observations

```
Offering public key:
```

```
Server accepts key:
```

This showed that SSH was still offering

```
id_ed25519
```

instead of the new key.

---

# Step 10 : Remove Old Keys from SSH Agent

```bash
ssh-add -D
```

Expected

```
All identities removed.
```

---

# Step 11 : Load Only New Key

```bash
ssh-add ~/.ssh/id_ed25519_github
```

Verify

```bash
ssh-add -l
```

---

# Step 12 : Delete Old Deploy Key

GitHub

```
Repository

↓

Settings

↓

Deploy Keys

↓

Delete
```

Removed

```
Latitude 5410 Ubuntu
```

This detached the old SSH key from the repository.

---

# Step 13 : Verify Authentication

```bash
ssh -T git@github.com
```

Success

```
Hi SysEngRahul!

You've successfully authenticated...
```

Now authentication belongs to the account rather than a single repository.

---

# Step 14 : Push Repository

Verify remote

```bash
git remote -v
```

Output

```
origin

git@github.com:SysEngRahul/embedded-system-projects.git
```

Push

```bash
git push -u origin main
```

Result

```
[new branch]

main -> main
```

Repository successfully uploaded.

---

# Step 15 : Make New Key the Default

Rename

```bash
mv ~/.ssh/id_ed25519 ~/.ssh/id_ed25519_old

mv ~/.ssh/id_ed25519.pub ~/.ssh/id_ed25519_old.pub

mv ~/.ssh/id_ed25519_github ~/.ssh/id_ed25519

mv ~/.ssh/id_ed25519_github.pub ~/.ssh/id_ed25519.pub
```

Update configuration

```text
Host github.com
    HostName github.com
    User git
    IdentityFile ~/.ssh/id_ed25519
    IdentitiesOnly yes

Host ubuntu-vm
    HostName 192.168.122.52
    User rahul_vm
```

---

# Final Architecture

```
                     Laptop
                        │
                        ▼
               ~/.ssh/id_ed25519
                        │
                        ▼
          GitHub Authentication Key
                        │
                        ▼
              GitHub Account (SysEngRahul)
                        │
      ┌─────────────────┼─────────────────┐
      ▼                 ▼                 ▼
embedded-system   c-unit-testing      cpp_prog
   -projects      -with-coverage
                        │
                   Future Projects
```

---

# Interview Talking Points

If an interviewer asks **"What challenge did you face while setting up GitHub?"**, you can confidently say:

> "Initially I configured my SSH key as a repository Deploy Key. I noticed `ssh -T git@github.com` authenticated me as `SysEngRahul/c-unit-testing-with-coverage` instead of my GitHub account. That indicated the key was repository-specific. I generated a dedicated account authentication key, added it under GitHub's SSH and GPG Keys, configured `~/.ssh/config` with `IdentitiesOnly yes`, verified the active key using `ssh -vT`, removed the repository Deploy Key, and switched to a single account-level SSH key. Now all of my repositories use the same authentication key, which is the standard setup for a personal development machine."

This is a concise explanation that demonstrates both the troubleshooting process and the underlying concepts, which interviewers appreciate far more than simply saying "I fixed an SSH issue."

